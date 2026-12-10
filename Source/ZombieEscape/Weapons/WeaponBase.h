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

	/** Assigns the data asset. Ammo < 0 means a full magazine and reserve; otherwise it is loaded first, the rest kept in reserve. */
	void InitializeWeapon(UWeaponData* InData, int32 InAmmo = -1);

	/** Fires towards Direction (world space, Z ignored) if the cooldown and ammo allow it. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	bool TryFire(const FVector& Direction);

	/** Adds reserve ammo up to the maximum and returns the amount actually added. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	int32 AddAmmo(int32 Amount);

	UFUNCTION(BlueprintPure, Category = "Weapon")
	UWeaponData* GetWeaponData() const { return Data; }

	/** Reserve ammo (outside the magazine). */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	int32 GetAmmo() const { return Ammo; }

	/** Whether the weapon fires from a magazine that has to be reloaded. */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool UsesMagazine() const;

	UFUNCTION(BlueprintPure, Category = "Weapon")
	int32 GetMagazineAmmo() const { return MagazineAmmo; }

	/** Magazine capacity, including the wielder's ammo bonus (extended magazine item). */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	int32 GetMagazineSize() const;

	/** Starts reloading the magazine from the reserve. False if not needed or not possible. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	bool StartReload();

	/** Stops a reload in progress without loading anything. */
	void CancelReload();

	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool IsReloading() const { return bReloading; }

	/** Seconds since the last successful shot or swing (negative if it never fired). Drives the swing animation. */
	float GetTimeSinceLastFire() const;

	/** 0-1 progress of the current reload (0 when not reloading). */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	float GetReloadProgress() const;

	UFUNCTION(BlueprintPure, Category = "Weapon")
	int32 GetMaxAmmo() const;

	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool HasInfiniteAmmo() const;

	/** Whether the weapon can still shoot, now or after a reload. */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool HasAmmo() const;

	/** Whether the next shot is ready in the magazine (always true without magazine if there is ammo). */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool HasLoadedShot() const;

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
	void FinishReload();
	int32 GetAmmoPerShot() const;

	int32 Ammo = 0;
	int32 MagazineAmmo = 0;
	double NextFireTime = 0.0;
	double LastFireTime = -1.0;
	bool bReloading = false;
	double ReloadStartTime = 0.0;
	float ReloadDuration = 0.f;
	FTimerHandle ReloadTimer;
};
