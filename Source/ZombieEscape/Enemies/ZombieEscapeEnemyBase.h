// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ZombieEscapeEnemyBase.generated.h"

class APickupBase;
class UHealthComponent;
class USkeletalMesh;
class AZombieEscapeEnemyBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEnemyDiedSignature, AZombieEscapeEnemyBase*, Enemy, AActor*, Killer);

/** One line of a zombie's loot table. */
USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FLootEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot")
	TSubclassOf<APickupBase> PickupClass;

	/** Probability (0-1) that this line drops. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot", meta = (ClampMin = "0", ClampMax = "1"))
	float Chance = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot", meta = (ClampMin = "1"))
	int32 MinCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot", meta = (ClampMin = "1"))
	int32 MaxCount = 1;
};

/**
 * Base zombie: health, stats, attack cycle (wind-up -> hit -> cooldown) and loot.
 * Decisions are taken by AZombieAIController's behavior tree, which calls the public
 * query/attack functions below. Subclasses override ExecuteAttack for ranged/explosive variants.
 */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AZombieEscapeEnemyBase : public ACharacter
{
	GENERATED_BODY()

public:
	AZombieEscapeEnemyBase();

	/** Scales health and damage (dungeon difficulty). Call before or right after spawning. */
	UFUNCTION(BlueprintCallable, Category = "Stats")
	void ApplyDifficulty(float HealthMultiplier, float DamageMultiplier);

	// --- AI queries ---

	/** True once the spawn delay has passed and the zombie is alive. */
	UFUNCTION(BlueprintPure, Category = "AI")
	bool IsActive() const;

	UFUNCTION(BlueprintPure, Category = "AI")
	bool IsDead() const;

	UFUNCTION(BlueprintPure, Category = "AI")
	bool IsAttacking() const { return bAttacking; }

	UFUNCTION(BlueprintPure, Category = "AI")
	bool CanAttack() const;

	/** True while a special action (boss ability, stun) owns the body: the behavior tree stands by. */
	UFUNCTION(BlueprintPure, Category = "AI")
	virtual bool IsBusy() const { return false; }

	/** Gap between the two capsules (<= 0 when touching). */
	UFUNCTION(BlueprintPure, Category = "AI")
	float GetDistanceTo2D(const AActor* Target) const;

	UFUNCTION(BlueprintPure, Category = "AI")
	bool IsInAttackRange(const AActor* Target) const;

	/** True when a ranged zombie should back off from Target. */
	UFUNCTION(BlueprintPure, Category = "AI")
	bool IsTooClose(const AActor* Target) const;

	/** Removes every loot line (summoned minions). */
	void DisableLoot() { LootTable.Reset(); }

	/** Starts the attack wind-up against Target. */
	UFUNCTION(BlueprintCallable, Category = "AI")
	void StartAttack(AActor* Target);

	FORCEINLINE float GetDetectionRadius() const { return DetectionRadius; }
	FORCEINLINE float GetAttackRange() const { return AttackRange; }

	FORCEINLINE float GetAttackWindup() const { return AttackWindup; }

	/** Seconds since the last attack started (wind-up included); negative if it never attacked. For the animation. */
	float GetTimeSinceAttackStart() const;
	FORCEINLINE float GetPreferredMinDistance() const { return PreferredMinDistance; }
	FORCEINLINE float GetKnockbackResistance() const { return KnockbackResistance; }
	FORCEINLINE float GetMovementSpeed() const { return MovementSpeed; }
	FORCEINLINE UHealthComponent* GetHealthComponent() const { return HealthComponent; }

	UPROPERTY(BlueprintAssignable, Category = "Stats")
	FOnEnemyDiedSignature OnEnemyDied;

protected:
	virtual void BeginPlay() override;

	/** Performs the hit once the wind-up ends. Default: melee damage if the target is still in reach. */
	virtual void ExecuteAttack(AActor* Target);

	UFUNCTION()
	virtual void HandleDeath(UHealthComponent* DeadComponent, AActor* Killer);

	UFUNCTION()
	virtual void HandleHealthChanged(UHealthComponent* ChangedComponent, float CurrentHealth, float InMaxHealth, float Delta);

	/** Short white overlay on the mesh when hit (material from DA_GameFeedback). */
	void FlashHit();

	virtual void DropLoot();

	/** Helper for subclass constructors: swaps the Synty zombie mesh (null is ignored). */
	void SetZombieMesh(USkeletalMesh* NewMesh);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	TObjectPtr<UHealthComponent> HealthComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats", meta = (ClampMin = "1"))
	float MaxHealth = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats", meta = (ClampMin = "0"))
	float MovementSpeed = 250.f;

	/** 0 = fully pushed by knockback, 1 = immovable. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats", meta = (ClampMin = "0", ClampMax = "1"))
	float KnockbackResistance = 0.f;

	// --- Attack ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = "0"))
	float AttackDamage = 10.f;

	/** Gap between capsules at which the zombie attacks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = "0"))
	float AttackRange = 60.f;

	/** Telegraph time between deciding to attack and the hit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = "0"))
	float AttackWindup = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = "0"))
	float AttackCooldown = 1.f;

	// --- Perception ---

	/** Distance at which the zombie notices the player. Once noticed it never forgets (rooms are closed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI", meta = (ClampMin = "0"))
	float DetectionRadius = 1800.f;

	/** Ranged zombies back off when the target is closer than this (0 = never). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI", meta = (ClampMin = "0"))
	float PreferredMinDistance = 0.f;

	/** Seconds after spawning before the zombie starts acting. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI", meta = (ClampMin = "0"))
	float SpawnDelay = 0.6f;

	// --- Loot ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot")
	TArray<FLootEntry> LootTable;

	/** Seconds the corpse stays before being removed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot", meta = (ClampMin = "0"))
	float CorpseLifeSpan = 4.f;

	float DamageMultiplier = 1.f;

private:
	void FinishAttack(TWeakObjectPtr<AActor> Target);

	FTimerHandle HitFlashTimer;
	bool bAttacking = false;
	double NextAttackTime = 0.0;
	double AttackStartTime = -1.0;
	double ActiveFromTime = 0.0;
	float PendingHealthMultiplier = 1.f;
	FTimerHandle AttackTimer;
};
