// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Enemies/ZombieEscapeEnemyBase.h"
#include "Weapons/StatusEffectComponent.h"
#include "ZombieTypes.generated.h"

class AZombieEscapeProjectile;

/** Slow, average zombie. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AZombieBasic : public AZombieEscapeEnemyBase
{
	GENERATED_BODY()

public:
	AZombieBasic();
};

/** Fast and fragile. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AZombieRunner : public AZombieEscapeEnemyBase
{
	GENERATED_BODY()

public:
	AZombieRunner();
};

/** Slow, huge health, hits hard and barely reacts to knockback. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AZombieTank : public AZombieEscapeEnemyBase
{
	GENERATED_BODY()

public:
	AZombieTank();
};

/** Ranged: keeps its distance and spits poison projectiles. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AZombieSpitter : public AZombieEscapeEnemyBase
{
	GENERATED_BODY()

public:
	AZombieSpitter();

protected:
	virtual void ExecuteAttack(AActor* Target) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	float SpitSpeed = 750.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	TArray<FStatusEffectSpec> SpitEffects;
};

/** Runs at the player and explodes when close or when killed, hurting everything around (zombies too). */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AZombieExploder : public AZombieEscapeEnemyBase
{
	GENERATED_BODY()

public:
	AZombieExploder();

protected:
	virtual void ExecuteAttack(AActor* Target) override;
	virtual void HandleDeath(UHealthComponent* DeadComponent, AActor* Killer) override;

	void Explode();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosion")
	float ExplosionRadius = 320.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosion")
	float ExplosionDamage = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Explosion")
	float ExplosionKnockback = 900.f;

private:
	bool bExploded = false;
};
