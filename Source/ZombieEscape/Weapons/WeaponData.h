// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Weapons/StatusEffectComponent.h"
#include "WeaponData.generated.h"

class UStaticMesh;
class USoundBase;
class AZombieEscapeProjectile;

UENUM(BlueprintType)
enum class EWeaponFireMode : uint8
{
	/** Spawns a travelling projectile. */
	Projectile,
	/** Instant hit along a line trace. */
	Trace,
	/** Short-range arc in front of the wielder. */
	Melee
};

UENUM(BlueprintType)
enum class EWeaponRarity : uint8
{
	Common,
	/** Less frequent as loot; the lucky plate item makes it more likely. */
	Rare
};

/**
 * Static description of a weapon. Each weapon of the game is one Data Asset of this class
 * (see Content/Weapons/Data, created by Tools/Python/setup_gameplay_assets.py).
 */
UCLASS(BlueprintType)
class ZOMBIEESCAPE_API UWeaponData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	bool UsesMagazine() const { return MagazineSize > 0 && FireMode != EWeaponFireMode::Melee; }

	/** Seconds between two shots. */
	float GetFireInterval() const { return 1.f / FMath::Max(0.1f, FireRate); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	EWeaponFireMode FireMode = EWeaponFireMode::Projectile;

	// --- Stats ---

	/** Damage per projectile, pellet or melee hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0"))
	float Damage = 10.f;

	/** Shots per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0.1"))
	float FireRate = 4.f;

	/** Max distance in cm (projectile travel, trace length or melee reach). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "10"))
	float Range = 1200.f;

	/** Projectiles or traces per shot (shotguns). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1"))
	int32 PelletsPerShot = 1;

	/** Total spread cone in degrees. Pellets are spread evenly inside it, single shots randomly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0", ClampMax = "180"))
	float SpreadAngle = 0.f;

	// --- Projectile ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile", meta = (EditCondition = "FireMode == EWeaponFireMode::Projectile"))
	TSubclassOf<AZombieEscapeProjectile> ProjectileClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile", meta = (ClampMin = "100", EditCondition = "FireMode == EWeaponFireMode::Projectile"))
	float ProjectileSpeed = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile", meta = (ClampMin = "1", EditCondition = "FireMode == EWeaponFireMode::Projectile"))
	float ProjectileRadius = 12.f;

	// --- Melee ---

	/** Width of the melee swing in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "10", ClampMax = "360", EditCondition = "FireMode == EWeaponFireMode::Melee"))
	float MeleeArcAngle = 100.f;

	// --- Ammo ---

	/** Unlimited reserve. A weapon with a magazine still has to reload it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo")
	bool bInfiniteAmmo = false;

	/** Reserve ammo cap (ammo outside the magazine). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "1", EditCondition = "!bInfiniteAmmo"))
	int32 MaxAmmo = 60;

	/** Shots loaded in the weapon before it has to reload (R) from the reserve. 0 = no magazine (melee). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "0"))
	int32 MagazineSize = 0;

	/** Seconds a reload takes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "0", EditCondition = "MagazineSize > 0"))
	float ReloadTime = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "1", EditCondition = "!bInfiniteAmmo"))
	int32 AmmoPerShot = 1;

	// --- Effects ---

	/**
	 * Knockback effects of trace weapons are scaled by the distance to the target: PointBlankKnockbackMultiplier
	 * at the muzzle, falling linearly to MaxRangeKnockbackMultiplier at the weapon's range (shotgun bump).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	bool bKnockbackScalesWithDistance = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0", EditCondition = "bKnockbackScalesWithDistance"))
	float PointBlankKnockbackMultiplier = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0", EditCondition = "bKnockbackScalesWithDistance"))
	float MaxRangeKnockbackMultiplier = 0.4f;

	/** Knockback multiplier for a hit at Distance cm (1 when bKnockbackScalesWithDistance is off). */
	float GetKnockbackMultiplier(float Distance, float InRange) const;

	/** Secondary effects rolled on every hit (fire, poison, knockback). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	TArray<FStatusEffectSpec> StatusEffects;

	// --- Presentation ---

	/** Optional mesh for the pickup and the hand. A tinted cube is used when empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	FVector MeshScale = FVector(0.4f, 0.12f, 0.12f);

	/** Colour of each material slot of Mesh. Empty: the mesh takes Color. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TArray<FLinearColor> MeshSlotColors;

	/** Tint for prototype meshes, projectiles and HUD. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	FLinearColor Color = FLinearColor(1.f, 0.8f, 0.2f);

	/** Optional. The generic shot/swing sound of DA_GameFeedback is used when empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TObjectPtr<USoundBase> FireSound;

	/** The player holds the arm up (one-handed aim pose) while firing this weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	bool bRaiseArmWhenFiring = false;

	/** Camera kick per shot (1 = pistol). Only used if the character's bCameraRecoilOnFire is on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation", meta = (ClampMin = "0"))
	float RecoilStrength = 1.f;

	/** Whether this weapon can appear as loot or in treasure rooms. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
	bool bCanDrop = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (EditCondition = "bCanDrop"))
	EWeaponRarity Rarity = EWeaponRarity::Common;
};
