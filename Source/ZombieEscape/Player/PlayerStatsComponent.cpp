// Copyright Epic Games, Inc. All Rights Reserved.

#include "Player/PlayerStatsComponent.h"

#include "Core/HealthComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ZombieEscape.h"

UPlayerStatsComponent::UPlayerStatsComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UPlayerStatsComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const UHealthComponent* Health = GetOwner()->FindComponentByClass<UHealthComponent>())
	{
		BaseMaxHealth = Health->GetMaxHealth();
	}
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		BaseWalkSpeed = Character->GetCharacterMovement()->MaxWalkSpeed;
	}
	Recalculate();
}

float UPlayerStatsComponent::GetBaseValue(EPlayerStat Stat) const
{
	return Stat == EPlayerStat::MaxHealth ? BaseMaxHealth : GetDefaultStatValue(Stat);
}

float UPlayerStatsComponent::GetDefaultStatValue(EPlayerStat Stat)
{
	switch (Stat)
	{
	case EPlayerStat::MaxHealth:       return 100.f;
	case EPlayerStat::DamageReduction:
	case EPlayerStat::LifeOnKill:
	case EPlayerStat::AmmoSaveChance:
	case EPlayerStat::PoisonImmunity:
	case EPlayerStat::MagnetRadius:
	case EPlayerStat::LifeOnBossKill:  return 0.f;
	default:                           return 1.f; // Multipliers.
	}
}

float UPlayerStatsComponent::ComputeStat(EPlayerStat Stat, float Base, float Flat, float Percent)
{
	const float Value = (Base + Flat) * FMath::Max(0.f, 1.f + Percent);
	switch (Stat)
	{
	case EPlayerStat::DamageReduction: return FMath::Clamp(Value, 0.f, 0.8f);
	case EPlayerStat::AmmoSaveChance:  return FMath::Clamp(Value, 0.f, 0.75f);
	case EPlayerStat::MaxHealth:       return FMath::Max(1.f, Value);
	case EPlayerStat::LifeOnKill:
	case EPlayerStat::PoisonImmunity:
	case EPlayerStat::MagnetRadius:
	case EPlayerStat::LifeOnBossKill:  return FMath::Max(0.f, Value);
	default:                           return FMath::Max(0.1f, Value);
	}
}

float UPlayerStatsComponent::GetStat(EPlayerStat Stat) const
{
	const uint8 Index = uint8(Stat);
	if (Index >= uint8(EPlayerStat::Count))
	{
		return 0.f;
	}
	return ComputeStat(Stat, GetBaseValue(Stat), FlatBonus[Index], PercentBonus[Index]);
}

void UPlayerStatsComponent::AddPassiveItem(UPassiveItemData* Item)
{
	if (Item == nullptr)
	{
		return;
	}

	Items.Add(Item);
	Recalculate();

	if (Item->HealOnPickup > 0.f)
	{
		if (UHealthComponent* Health = GetOwner()->FindComponentByClass<UHealthComponent>())
		{
			Health->Heal(Item->HealOnPickup);
		}
	}

	UE_LOG(LogZombieEscape, Log, TEXT("Passive item: %s (%d total)."), *Item->DisplayName.ToString(), Items.Num());
	OnPassiveItemAdded.Broadcast(Item);
}

void UPlayerStatsComponent::Recalculate()
{
	FMemory::Memzero(FlatBonus);
	FMemory::Memzero(PercentBonus);
	BonusHitEffects.Reset();

	for (const UPassiveItemData* Item : Items)
	{
		if (Item == nullptr)
		{
			continue;
		}
		for (const FStatModifier& Modifier : Item->Modifiers)
		{
			const uint8 Index = uint8(Modifier.Stat);
			if (Index >= uint8(EPlayerStat::Count))
			{
				continue;
			}
			(Modifier.Operation == EStatModifierOp::Add ? FlatBonus : PercentBonus)[Index] += Modifier.Value;
		}
		BonusHitEffects.Append(Item->BonusHitEffects);
	}

	ApplyStats();
	OnStatsChanged.Broadcast();
}

void UPlayerStatsComponent::ApplyStats()
{
	if (UHealthComponent* Health = GetOwner()->FindComponentByClass<UHealthComponent>())
	{
		const float OldMax = Health->GetMaxHealth();
		const float NewMax = GetStat(EPlayerStat::MaxHealth);
		if (!FMath::IsNearlyEqual(OldMax, NewMax))
		{
			Health->SetMaxHealth(NewMax, false);
			if (NewMax > OldMax)
			{
				Health->Heal(NewMax - OldMax); // Extra max health comes filled.
			}
		}
		Health->SetIncomingDamageMultiplier(1.f - GetStat(EPlayerStat::DamageReduction));
	}

	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		// Scale relative to the last applied multiplier so temporary slows (poison) keep working.
		const float NewMultiplier = GetStat(EPlayerStat::MoveSpeed);
		UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
		Movement->MaxWalkSpeed *= NewMultiplier / AppliedWalkSpeedMultiplier;
		AppliedWalkSpeedMultiplier = NewMultiplier;
	}
}

void UPlayerStatsComponent::NotifyEnemyKilled()
{
	HealBy(GetStat(EPlayerStat::LifeOnKill));
}

void UPlayerStatsComponent::NotifyBossKilled()
{
	HealBy(GetStat(EPlayerStat::LifeOnBossKill));
}

void UPlayerStatsComponent::HealBy(float Heal)
{
	if (Heal > 0.f)
	{
		if (UHealthComponent* Health = GetOwner()->FindComponentByClass<UHealthComponent>())
		{
			Health->Heal(Heal);
		}
	}
}
