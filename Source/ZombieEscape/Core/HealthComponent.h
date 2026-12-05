// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HealthComponent.generated.h"

class UHealthComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnHealthChangedSignature, UHealthComponent*, HealthComponent, float, CurrentHealth, float, MaxHealth, float, Delta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDeathSignature, UHealthComponent*, HealthComponent, AActor*, Killer);

/**
 * Reusable health for any actor (player, zombies, destructibles).
 * Listens to the owner's OnTakeAnyDamage, so UGameplayStatics::ApplyDamage works out of the box.
 */
UCLASS(ClassGroup = (Core), meta = (BlueprintSpawnableComponent))
class ZOMBIEESCAPE_API UHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHealthComponent();

	/** Applies damage and returns the amount actually removed. Ignored while dead or invulnerable. */
	UFUNCTION(BlueprintCallable, Category = "Health")
	float ApplyDamage(float Amount, AActor* DamageCauser = nullptr);

	/** Restores health up to MaxHealth and returns the amount actually healed. */
	UFUNCTION(BlueprintCallable, Category = "Health")
	float Heal(float Amount);

	/** Kills the owner immediately, ignoring invulnerability. */
	UFUNCTION(BlueprintCallable, Category = "Health")
	void Kill(AActor* Killer = nullptr);

	/** Changes MaxHealth (e.g. passive items). Current health keeps its ratio when bScaleCurrent is true. */
	UFUNCTION(BlueprintCallable, Category = "Health")
	void SetMaxHealth(float NewMaxHealth, bool bScaleCurrent = false);

	UFUNCTION(BlueprintCallable, Category = "Health")
	void SetInvulnerabilityAfterHit(float Seconds) { InvulnerabilityAfterHit = FMath::Max(0.f, Seconds); }

	/** Scales every incoming hit (armour, passive items). 1 = normal, 0.5 = half damage. */
	UFUNCTION(BlueprintCallable, Category = "Health")
	void SetIncomingDamageMultiplier(float Multiplier) { IncomingDamageMultiplier = FMath::Max(0.f, Multiplier); }

	UFUNCTION(BlueprintPure, Category = "Health")
	float GetIncomingDamageMultiplier() const { return IncomingDamageMultiplier; }

	UFUNCTION(BlueprintPure, Category = "Health")
	float GetCurrentHealth() const { return CurrentHealth; }

	UFUNCTION(BlueprintPure, Category = "Health")
	float GetMaxHealth() const { return MaxHealth; }

	UFUNCTION(BlueprintPure, Category = "Health")
	float GetHealthPercent() const { return MaxHealth > 0.f ? CurrentHealth / MaxHealth : 0.f; }

	UFUNCTION(BlueprintPure, Category = "Health")
	bool IsDead() const { return bIsDead; }

	UFUNCTION(BlueprintPure, Category = "Health")
	bool IsInvulnerable() const;

	UPROPERTY(BlueprintAssignable, Category = "Health")
	FOnHealthChangedSignature OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Health")
	FOnDeathSignature OnDeath;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health", meta = (ClampMin = "1"))
	float MaxHealth = 100.f;

	/** Seconds of invulnerability after taking damage (0 = none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health", meta = (ClampMin = "0"))
	float InvulnerabilityAfterHit = 0.f;

private:
	UFUNCTION()
	void HandleTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType,
		AController* InstigatedBy, AActor* DamageCauser);

	void Die(AActor* Killer);

	UPROPERTY(VisibleInstanceOnly, Category = "Health")
	float CurrentHealth = 0.f;

	bool bIsDead = false;
	float IncomingDamageMultiplier = 1.f;
	double InvulnerableUntil = 0.0;
};
