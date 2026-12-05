// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Items/PassiveItemData.h"
#include "PlayerStatsComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPassiveItemAddedSignature, UPassiveItemData*, Item);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlayerStatsChangedSignature);

/**
 * Player statistics modified by passive items. Every item's modifiers accumulate for the whole run:
 *   Stat = (Base + sum of Add) * (1 + sum of AddPercent)
 * The component pushes the results to the systems that use them (health, movement); weapons and
 * loot query GetStat when they need a value.
 */
UCLASS(ClassGroup = (Player), meta = (BlueprintSpawnableComponent))
class ZOMBIEESCAPE_API UPlayerStatsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPlayerStatsComponent();

	UFUNCTION(BlueprintCallable, Category = "Stats")
	void AddPassiveItem(UPassiveItemData* Item);

	UFUNCTION(BlueprintPure, Category = "Stats")
	float GetStat(EPlayerStat Stat) const;

	UFUNCTION(BlueprintPure, Category = "Stats")
	bool HasItem(const UPassiveItemData* Item) const { return Items.Contains(Item); }

	const TArray<TObjectPtr<UPassiveItemData>>& GetItems() const { return Items; }

	/** Effects every hit of every weapon may apply (collected from items). */
	const TArray<FStatusEffectSpec>& GetBonusHitEffects() const { return BonusHitEffects; }

	/** Called when the player kills a zombie (life on kill). */
	void NotifyEnemyKilled();

	/** Called when a boss dies (life on boss kill). */
	void NotifyBossKilled();

	/** Value of a stat with no items (MaxHealth uses the owner's health instead at runtime). */
	static float GetDefaultStatValue(EPlayerStat Stat);

	/** (Base + Flat) * (1 + Percent), clamped to the stat's valid range. */
	static float ComputeStat(EPlayerStat Stat, float Base, float Flat, float Percent);

	UPROPERTY(BlueprintAssignable, Category = "Stats")
	FOnPassiveItemAddedSignature OnPassiveItemAdded;

	UPROPERTY(BlueprintAssignable, Category = "Stats")
	FOnPlayerStatsChangedSignature OnStatsChanged;

protected:
	virtual void BeginPlay() override;

private:
	float GetBaseValue(EPlayerStat Stat) const;
	void Recalculate();
	void ApplyStats();
	void HealBy(float Heal);

	UPROPERTY(VisibleInstanceOnly, Category = "Stats")
	TArray<TObjectPtr<UPassiveItemData>> Items;

	TArray<FStatusEffectSpec> BonusHitEffects;

	float FlatBonus[uint8(EPlayerStat::Count)] = {};
	float PercentBonus[uint8(EPlayerStat::Count)] = {};

	float BaseMaxHealth = 100.f;
	float BaseWalkSpeed = 500.f;
	float AppliedWalkSpeedMultiplier = 1.f;
};
