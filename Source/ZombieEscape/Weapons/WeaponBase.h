// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Items/PassiveItemData.h"
#include "WeaponBase.generated.h"

class UStaticMeshComponent;
class UWeaponData;
class AWeaponBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWeaponFiredSignature, AWeaponBase*, Weapon, FVector, Direction);

/**
 * Runtime instance of a weapon held by a pawn. Stats come from a UWeaponData asset; the actor keeps
 * the per-instance state (ammo, cooldown) and performs the shot according to the data's fire mode.
 */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AWeaponBase : public AActor
{
	GENERATED_BODY()

public:
	AWeaponBase();

	/** Assigns the data asset. Ammo < 0 means a full magazine. */
	void InitializeWeapon(UWeaponData* InData, int32 InAmmo = -1);

	/** Fires towards Direction (world space, Z ignored) if the cooldown and ammo allow it. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	bool TryFire(const FVector& Direction);

	/** Adds ammo up to the maximum and returns the amount actually added. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	int32 AddAmmo(int32 Amount);

	UFUNCTION(BlueprintPure, Category = "Weapon")
	UWeaponData* GetWeaponData() const { return Data; }

	UFUNCTION(BlueprintPure, Category = "Weapon")
	int32 GetAmmo() const { return Ammo; }

	UFUNCTION(BlueprintPure, Category = "Weapon")
	int32 GetMaxAmmo() const;

	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool HasInfiniteAmmo() const;

	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool HasAmmo() const;

	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool IsAmmoFull() const;

	/** Shows or hides the weapon in the wielder's hand. */
	void SetEquipped(bool bEquipped);

	/** Fired after every successful shot (camera recoil, HUD...). */
	UPROPERTY(BlueprintAssignable, Category = "Weapon")
	FOnWeaponFiredSignature OnFired;

protected:
	virtual void FireProjectiles(const FVector& Origin, const FVector& Direction);
	virtual void FireTraces(const FVector& Origin, const FVector& Direction);
	virtual void FireMelee(const FVector& Origin, const FVector& Direction);

	/** Direction of pellet Index out of Count inside the data's spread cone. */
	FVector GetPelletDirection(const FVector& Direction, int32 Index, int32 Count) const;

	AController* GetOwnerController() const;

	/** Wielder stat from passive items (1 for multipliers / 0 otherwise when the wielder has no stats). */
	float GetWielderStat(EPlayerStat Stat) const;

	/** Damage per hit including the wielder's damage multiplier. */
	float GetHitDamage() const;

	/** Weapon effects plus the wielder's bonus hit effects. */
	TArray<FStatusEffectSpec> GetHitEffects() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
	TObjectPtr<UStaticMeshComponent> WeaponMesh;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Weapon")
	TObjectPtr<UWeaponData> Data;

	/** How long the debug tracer / swing arc stays visible (prototype feedback until Niagara in phase 6). */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	float DebugFeedbackTime = 0.06f;

private:
	int32 Ammo = 0;
	double NextFireTime = 0.0;
};
