// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Enemies/ZombieEscapeEnemyBase.h"
#include "Weapons/StatusEffectComponent.h"
#include "ZombieBosses.generated.h"

class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EBossAbility : uint8
{
	/** Telegraphed straight dash; stunned if it hits a wall. */
	Charge,
	/** Calls a wave of zombies. */
	Summon,
	/** Poison puddles under and around the player. */
	PoisonPuddles,
	/** Fan of poison spit projectiles. */
	PoisonVolley,
	/** Area hit with knockback around the boss; armoured bosses are exposed afterwards. */
	GroundSlam
};

/** One ability of the boss repertoire, usable while the boss's health is inside [MinHealthFraction, MaxHealthFraction]. */
USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FBossAbilityEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability")
	EBossAbility Ability = EBossAbility::Charge;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability", meta = (ClampMin = "0"))
	float Cooldown = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability", meta = (ClampMin = "0", ClampMax = "1"))
	float MinHealthFraction = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability", meta = (ClampMin = "0", ClampMax = "1"))
	float MaxHealthFraction = 1.f;
};

UENUM(BlueprintType)
enum class EBossState : uint8
{
	/** Behavior tree in control (chase / basic attack). */
	Idle,
	/** Winding up an ability: the player's cue to react. */
	Telegraph,
	/** Performing the ability. */
	Acting,
	/** Short pause after an ability, or stunned. */
	Recovering
};

/**
 * Base of the five bosses. Between abilities the normal zombie behavior tree drives it; every
 * AbilityCheckInterval it picks a ready ability that matches its current health phase and runs
 * Telegraph -> Acting -> Recovering while IsBusy() keeps the tree on standby.
 */
UCLASS(Abstract, Blueprintable)
class ZOMBIEESCAPE_API AZombieBoss : public AZombieEscapeEnemyBase
{
	GENERATED_BODY()

public:
	AZombieBoss();

	virtual void Tick(float DeltaSeconds) override;
	virtual bool IsBusy() const override { return State != EBossState::Idle; }
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintPure, Category = "Boss")
	FText GetBossName() const { return BossName; }

	UFUNCTION(BlueprintPure, Category = "Boss")
	EBossState GetBossState() const { return State; }

	/** True while an armoured boss has its guard down. */
	UFUNCTION(BlueprintPure, Category = "Boss")
	bool IsArmorExposed() const;

protected:
	virtual void BeginPlay() override;
	virtual void HandleDeath(UHealthComponent* DeadComponent, AActor* Killer) override;

	/** Fraction of health left (0-1). */
	float GetHealthFraction() const;

	/** Speed-up applied to cooldowns in later phases (Hive Mind). */
	virtual float GetCooldownScale() const { return 1.f; }

	void TryStartAbility();
	void BeginAbility(int32 EntryIndex);
	void EnterState(EBossState NewState, float Duration);

	void StartActing();
	void TickActing(float DeltaSeconds);
	void FinishAbility(float RecoverTime);

	/** Sways the mesh while stunned by a wall; puts it back upright otherwise. */
	void UpdateStunSway();

	// --- Ability implementations ---
	void DoSummon();
	void DoPoisonPuddles();
	void DoPoisonVolley();
	void DoGroundSlam();
	void SpawnSpit(const FVector& Direction, float Damage);
	AActor* GetTarget() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss")
	FText BossName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss")
	TArray<FBossAbilityEntry> Abilities;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss")
	float AbilityCheckInterval = 0.5f;

	/** Minimum seconds between two abilities. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss")
	float GlobalAbilityCooldown = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss")
	float TelegraphTime = 0.8f;

	// Charge
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Charge")
	float ChargeSpeed = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Charge")
	float ChargeMaxDuration = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Charge")
	float ChargeDamage = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Charge")
	float ChargeKnockback = 1000.f;

	/** Seconds stunned after crashing into a wall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Charge")
	float WallStunTime = 2.2f;

	/** While stunned by a wall the body sways side to side (roll) and a little back and forth (pitch), in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Charge", meta = (ClampMin = "0"))
	FVector2D StunSwayAngle = FVector2D(9.f, 4.f);

	/** Sways per second while stunned. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Charge", meta = (ClampMin = "0"))
	float StunSwayFrequency = 1.4f;

	/** Seconds at the start and end of the stun over which the sway fades in and out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Charge", meta = (ClampMin = "0"))
	float StunSwayBlendTime = 0.25f;

	// Summon
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Summon")
	TArray<TSubclassOf<AZombieEscapeEnemyBase>> SummonClasses;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Summon")
	int32 SummonCount = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Summon")
	int32 MaxMinions = 8;

	// Poison
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Poison")
	int32 PuddleCount = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Poison")
	float PuddleRadius = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Poison")
	float PuddleDamagePerSecond = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Poison")
	int32 VolleyCount = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Poison")
	float VolleySpread = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Poison")
	TArray<FStatusEffectSpec> PoisonEffects;

	/** Bright, unlit green of the poison spit, like the spitter zombie's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Poison")
	FLinearColor SpitColor = FLinearColor(0.3f, 2.f, 0.05f);

	// Ground slam / armour
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam")
	float SlamRadius = 420.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam")
	float SlamDamage = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam")
	float SlamKnockback = 1100.f;

	/** Armoured bosses take FrontDamageMultiplier from the front and WeakPointDamageMultiplier from behind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Armor")
	bool bHasArmor = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Armor")
	float FrontDamageMultiplier = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Armor")
	float WeakPointDamageMultiplier = 2.f;

	/** Seconds the armour stays open after a slam (all hits count as weak point hits). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Armor")
	float ArmorExposedTime = 3.f;

	EBossState State = EBossState::Idle;
	int32 CurrentAbility = INDEX_NONE;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<AZombieEscapeEnemyBase>> Minions;

	TArray<double> AbilityReadyTime;
	double StateEndTime = 0.0;
	double NextAbilityCheck = 0.0;
	double NextAbilityAllowed = 0.0;
	double ArmorExposedUntil = 0.0;
	double ActingStartTime = 0.0;
	FVector ChargeDirection = FVector::ZeroVector;
	float DefaultWalkSpeed = 0.f;
	bool bChargeHit = false;
	bool bWallStun = false;
	double WallStunStartTime = 0.0;
	FRotator MeshBaseRotation = FRotator::ZeroRotator;
};

/** Level 1. Charges in a straight line; crashing into a wall stuns him. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AZombieBossButcher : public AZombieBoss
{
	GENERATED_BODY()

public:
	AZombieBossButcher();
};

/** Level 2. Keeps her distance and calls waves of zombies. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AZombieBossHordeMother : public AZombieBoss
{
	GENERATED_BODY()

public:
	AZombieBossHordeMother();
};

/** Level 3. Ranged: poison spit and puddles under the player. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AZombieBossPatientZero : public AZombieBoss
{
	GENERATED_BODY()

public:
	AZombieBossPatientZero();

protected:
	virtual void ExecuteAttack(AActor* Target) override;
};

/** Level 4. Armoured front, weak point on the back; turns slowly, slams the ground and is exposed afterwards. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AZombieBossColossus : public AZombieBoss
{
	GENERATED_BODY()

public:
	AZombieBossColossus();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss|Armor")
	TObjectPtr<UStaticMeshComponent> WeakPointMesh;
};

/** Level 5. Three health phases that mix every previous boss's attacks, faster each phase. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AZombieBossHiveMind : public AZombieBoss
{
	GENERATED_BODY()

public:
	AZombieBossHiveMind();

protected:
	virtual float GetCooldownScale() const override;
	virtual void Tick(float DeltaSeconds) override;

private:
	int32 CurrentPhase = 0;
};

/** Hazard left by Patient Zero: telegraphs, then poisons the player while standing in it. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API APoisonPuddle : public AActor
{
	GENERATED_BODY()

public:
	APoisonPuddle();

	void Setup(float InRadius, float InDamagePerSecond, const TArray<FStatusEffectSpec>& InEffects);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Puddle")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, Category = "Puddle")
	float ArmTime = 0.9f;

	UPROPERTY(EditAnywhere, Category = "Puddle")
	float Lifetime = 7.f;

	UPROPERTY(EditAnywhere, Category = "Puddle")
	float DamageInterval = 0.5f;

private:
	TArray<FStatusEffectSpec> Effects;
	float Radius = 200.f;
	float DamagePerSecond = 10.f;
	float Age = 0.f;
	float DamageAccumulator = 0.f;
};
