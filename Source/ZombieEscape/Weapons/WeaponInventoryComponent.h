// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeaponInventoryComponent.generated.h"

class AWeaponBase;
class UWeaponData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInventoryChangedSignature);

/**
 * Two weapon slots. Picking up a weapon fills an empty slot or replaces the active weapon,
 * which is destroyed (no dropping, as in the design document).
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class ZOMBIEESCAPE_API UWeaponInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static constexpr int32 NumSlots = 2;

	UWeaponInventoryComponent();

	/** Adds a weapon (Ammo < 0 = full) and equips it. Returns the new weapon actor. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	AWeaponBase* AddWeapon(UWeaponData* WeaponData, int32 Ammo = -1);

	/** Activates the next occupied slot. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void SwitchWeapon();

	/** Fires the active weapon. Returns true if a shot was made. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool FireActiveWeapon(const FVector& Direction);

	/** Refills every weapon by Fraction of its max ammo. Returns the total ammo added (0 = nothing needed). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	int32 AddAmmoFraction(float Fraction);

	UFUNCTION(BlueprintPure, Category = "Inventory")
	AWeaponBase* GetActiveWeapon() const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	AWeaponBase* GetWeaponInSlot(int32 SlotIndex) const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetActiveSlot() const { return ActiveSlot; }

	/** Destroys every held weapon. */
	void ClearWeapons();

	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FOnInventoryChangedSignature OnInventoryChanged;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Skeletal mesh socket the active weapon is attached to (Synty's weapon socket on the UE4 skeleton). */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory")
	FName HandSocketName = TEXT("SOC_hand_r");

	/** Used when HandSocketName doesn't exist on the mesh. */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory")
	FName FallbackHandSocketName = TEXT("hand_r");

	/**
	 * Weapon placement relative to the hand socket. The weapon meshes were fitted to the Explorer pack's own rig;
	 * on the UE4 mannequin rig the player now uses, hand_r has other axes, so this turns them back (computed from
	 * both rigs' reference poses: same grip, barrel along the fingers).
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory")
	FTransform HandAttachOffset = FTransform(FRotator(13.94f, -178.28f, -179.97f), FVector(-7.689f, -0.114f, 0.907f));

private:
	void EquipSlot(int32 SlotIndex);

	UPROPERTY(VisibleInstanceOnly, Category = "Inventory")
	TArray<TObjectPtr<AWeaponBase>> Slots;

	int32 ActiveSlot = 0;
};
