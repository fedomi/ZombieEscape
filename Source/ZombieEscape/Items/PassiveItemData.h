// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Weapons/StatusEffectComponent.h"
#include "PassiveItemData.generated.h"

class UStaticMesh;

/** Player statistics that passive items can modify. */
UENUM(BlueprintType)
enum class EPlayerStat : uint8
{
	/** Flat health points added to the maximum. */
	MaxHealth,
	/** Walk speed multiplier. */
	MoveSpeed,
	/** Weapon damage multiplier. */
	Damage,
	/** Shots per second multiplier. */
	FireRate,
	/** Weapon reach multiplier. */
	Range,
	/** Projectile speed multiplier. */
	ProjectileSpeed,
	/** Fraction of incoming damage ignored (0-0.8). */
	DamageReduction,
	/** Health restored per zombie killed. */
	LifeOnKill,
	/** Chance (0-1) that a shot does not consume ammo. */
	AmmoSaveChance,
	/** Loot drop chance multiplier. */
	LootLuck,
	/** Weapon ammo capacity multiplier. */
	MaxAmmo,
	/** Immune to poison damage over time when >= 1. */
	PoisonImmunity,
	/** Radius in cm inside which ammo and coins fly to the player (0 = off). */
	MagnetRadius,
	/** Health restored when a boss dies. */
	LifeOnBossKill,
	/** Multiplier of the loot weight of rare weapons. */
	RareWeaponChance,

	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EStatModifierOp : uint8
{
	/** Value is added to the stat (flat). */
	Add,
	/** Value is a percentage added to the stat's multiplier (0.2 = +20%). */
	AddPercent
};

USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FStatModifier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modifier")
	EPlayerStat Stat = EPlayerStat::Damage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modifier")
	EStatModifierOp Operation = EStatModifierOp::AddPercent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modifier")
	float Value = 0.1f;
};

/**
 * A passive item: picked up once, its modifiers stay (and stack with other items) for the rest of the run.
 * One Data Asset per item in Content/Items/Data (created by Tools/Python/setup_phase56_assets.py).
 */
UCLASS(BlueprintType)
class ZOMBIEESCAPE_API UPassiveItemData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	TArray<FStatModifier> Modifiers;

	/** Extra effects rolled on every hit of every weapon (e.g. 20% chance to burn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	TArray<FStatusEffectSpec> BonusHitEffects;

	/** Health restored on pickup. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "0"))
	float HealOnPickup = 0.f;

	/** Price in shops. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0"))
	int32 Price = 15;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	FLinearColor Color = FLinearColor(0.3f, 0.6f, 1.f);

	/** Optional mesh (Blender models from Tools/Blender/build_item_models.py). A tinted sphere is used when empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TObjectPtr<UStaticMesh> Mesh;

	/** Colour of each material slot of Mesh. Empty: the whole mesh takes Color. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TArray<FLinearColor> MeshSlotColors;
};
