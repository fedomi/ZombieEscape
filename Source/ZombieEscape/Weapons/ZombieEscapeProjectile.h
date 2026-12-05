// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Weapons/StatusEffectComponent.h"
#include "ZombieEscapeProjectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;

/** Everything a projectile needs to know when it is fired. */
USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FProjectileParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile")
	float Damage = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile")
	float Speed = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile")
	float Range = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile")
	float Radius = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile")
	FLinearColor Color = FLinearColor(1.f, 0.8f, 0.2f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile")
	TArray<FStatusEffectSpec> Effects;
};

/**
 * Straight-flying projectile used by player weapons and ranged zombies.
 * Damages the first non-friendly actor it touches and dies at max range or on any blocking hit.
 */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API AZombieEscapeProjectile : public AActor
{
	GENERATED_BODY()

public:
	AZombieEscapeProjectile();

	virtual void Tick(float DeltaSeconds) override;

	/** Applies the shot parameters and launches the projectile along Direction (Z ignored). */
	void Launch(const FVector& Direction, const FProjectileParams& InParams);

	const FProjectileParams& GetParams() const { return Params; }

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnProjectileHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<USphereComponent> CollisionComponent;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UStaticMeshComponent> VisualMesh;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	FProjectileParams Params;
	FVector StartLocation;
	bool bHasHit = false;
};
