// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Items/PickupBase.h"
#include "Pickups.generated.h"

class UWeaponData;
class UPassiveItemData;
class UMaterialInterface;

/** Weapon lying on the floor. Interact to take it: it fills an empty slot or replaces the active weapon. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AWeaponPickup : public APickupBase
{
	GENERATED_BODY()

public:
	AWeaponPickup();

	/** Must be called before BeginPlay (deferred spawn) or right after spawning. */
	UFUNCTION(BlueprintCallable, Category = "Pickup")
	void SetWeaponData(UWeaponData* InData, int32 InAmmo = -1);

	UFUNCTION(BlueprintPure, Category = "Pickup")
	UWeaponData* GetWeaponData() const { return WeaponData; }

	virtual int32 GetDefaultShopPrice() const override { return 15; }

protected:
	virtual FText GetPromptText() const override;
	virtual void BeginPlay() override;
	virtual bool ApplyPickup(AZombieEscapeCharacter* Character) override;

	/** Leave empty to roll a random weapon from the game mode's loot pool. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup")
	TObjectPtr<UWeaponData> WeaponData;

	/** Ammo inside the weapon (-1 = full). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup")
	int32 Ammo = -1;

	/** Degrees the weapon is turned around its barrel on the floor: 90 lays it on its side, so the top-down
	 *  camera sees its profile instead of a thin line. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup")
	float FloorPitch = 90.f;

private:
	void RefreshVisuals();
};

/** Refills every held weapon by a fraction of its capacity. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AAmmoPickup : public APickupBase
{
	GENERATED_BODY()

public:
	AAmmoPickup();

	virtual int32 GetDefaultShopPrice() const override { return 6; }

protected:
	virtual FText GetPromptText() const override;
	virtual void BeginPlay() override;
	virtual bool ApplyPickup(AZombieEscapeCharacter* Character) override;
	virtual bool CanBeAttractedBy(const AZombieEscapeCharacter* Character) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup", meta = (ClampMin = "0.01", ClampMax = "1"))
	float AmmoFraction = 0.3f;

	/** Colours of the ammo box model's slots: crate, rounds, band. */
	UPROPERTY(EditDefaultsOnly, Category = "Pickup")
	TArray<FLinearColor> AmmoBoxColors = { FLinearColor(0.3f, 0.38f, 0.15f), FLinearColor(0.9f, 0.65f, 0.2f), FLinearColor(1.f, 0.8f, 0.1f) };
};

/** Run currency (spent in shops, phase 5). */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API ACoinPickup : public APickupBase
{
	GENERATED_BODY()

public:
	ACoinPickup();

protected:
	virtual EFeedbackSound GetPickupSound() const override { return EFeedbackSound::Coin; }
	virtual void BeginPlay() override;
	virtual bool ApplyPickup(AZombieEscapeCharacter* Character) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup", meta = (ClampMin = "1"))
	int32 Value = 1;

	/** Unlit (glowing) material so coins read at a glance over the toon-shaded rooms. Tinted per slot. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup")
	TObjectPtr<UMaterialInterface> CoinMaterial;

	/** Bright yellow; values above 1 glow a little with the bloom. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup")
	FLinearColor CoinColor = FLinearColor(1.5f, 1.2f, 0.f);

	/** Colour of the embossed star (the mesh's second material slot): darker, so it stands out on the coin. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup")
	FLinearColor StarColor = FLinearColor(0.9f, 0.3f, 0.f);

	/** Degrees the coin leans from lying flat (90 = on its edge). It spins around the vertical axis. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup", meta = (ClampMin = "0", ClampMax = "90"))
	float CoinTilt = 30.f;

	/** Uniform size multiplier of the coin mesh (1 = 25 cm wide). Bigger reads better from the top-down camera. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup", meta = (ClampMin = "0.1"))
	float CoinScale = 1.6f;
};

/** Key dropped by enemies: spent at a treasure room door (E) to open it. Picked up by walking over it. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AKeyPickup : public APickupBase
{
	GENERATED_BODY()

public:
	AKeyPickup();

protected:
	virtual EFeedbackSound GetPickupSound() const override { return EFeedbackSound::Coin; }
	virtual void BeginPlay() override;
	virtual bool ApplyPickup(AZombieEscapeCharacter* Character) override;

	/** Unlit material like the coins, so the key reads at a glance over the toon-shaded rooms. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup")
	TObjectPtr<UMaterialInterface> KeyMaterial;

	/** Pale steel blue: stands apart from the yellow coins. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup")
	FLinearColor KeyColor = FLinearColor(0.45f, 0.8f, 1.f);

	/** Degrees the key leans from lying flat, so its outline shows while it spins around the vertical axis. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup", meta = (ClampMin = "0", ClampMax = "90"))
	float KeyTilt = 30.f;

	/** Uniform size multiplier of the key mesh (1 = 40 cm long), so it reads from the top-down camera. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup", meta = (ClampMin = "0.1"))
	float KeyScale = 1.5f;
};

/** Stick of dynamite dropped by enemies: adds one to the player's dynamite (placed with Q). Picked up by walking over it. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API ADynamitePickup : public APickupBase
{
	GENERATED_BODY()

public:
	ADynamitePickup();

protected:
	virtual void BeginPlay() override;
	virtual bool ApplyPickup(AZombieEscapeCharacter* Character) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup", meta = (ClampMin = "1"))
	int32 Amount = 1;

	/** Lit "Color" material on every slot of the dynamite model. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup")
	TObjectPtr<UMaterialInterface> DynamiteMaterial;

	/** Colour of each slot of the model: sticks, bands, fuse, fuse tip. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup")
	TArray<FLinearColor> SlotColors;

	/** Uniform size multiplier of the model (1 = 27 cm long). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup", meta = (ClampMin = "0.1"))
	float DynamiteScale = 1.5f;
};

/** Restores health. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AHealthPickup : public APickupBase
{
	GENERATED_BODY()

public:
	AHealthPickup();

	virtual int32 GetDefaultShopPrice() const override { return 8; }

protected:
	virtual FText GetPromptText() const override;
	virtual void BeginPlay() override;
	virtual bool ApplyPickup(AZombieEscapeCharacter* Character) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup", meta = (ClampMin = "1"))
	float HealAmount = 25.f;

	/** Lit material on both slots of the medkit model (box and cross), tinted through its "Color" parameter. */
	UPROPERTY(EditDefaultsOnly, Category = "Pickup")
	TObjectPtr<UMaterialInterface> MedkitMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Pickup")
	FLinearColor BoxColor = FLinearColor(0.9f, 0.9f, 0.88f);

	UPROPERTY(EditDefaultsOnly, Category = "Pickup")
	FLinearColor CrossColor = FLinearColor(0.85f, 0.03f, 0.03f);
};

/** Passive item lying on a pedestal (treasure room, boss reward, shop). Interact to take it. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API APassiveItemPickup : public APickupBase
{
	GENERATED_BODY()

public:
	APassiveItemPickup();

	/** Must be called before BeginPlay (deferred spawn) or right after spawning. */
	UFUNCTION(BlueprintCallable, Category = "Pickup")
	void SetItemData(UPassiveItemData* InItem);

	UFUNCTION(BlueprintPure, Category = "Pickup")
	UPassiveItemData* GetItemData() const { return Item; }

	virtual int32 GetDefaultShopPrice() const override;

	/** Description shown under the prompt. */
	FText GetDescription() const;

protected:
	virtual FText GetPromptText() const override;
	virtual void BeginPlay() override;
	virtual bool ApplyPickup(AZombieEscapeCharacter* Character) override;

	/** Leave empty to roll a random item the player doesn't own yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickup")
	TObjectPtr<UPassiveItemData> Item;

	/** Uniform scale of the item's model (the Blender models are 30-50 cm, about the pedestal's width at 1.4). The
	 *  fallback sphere keeps its size. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pickup", meta = (ClampMin = "0.1"))
	float ItemModelScale = 1.4f;

private:
	void RefreshVisuals();
};
