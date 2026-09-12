// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZombieEscapeProjectile.generated.h"

class USphereComponent;
class UProjectileMovementComponent;

UCLASS()
class ZOMBIEESCAPE_API AZombieEscapeProjectile : public AActor
{
	GENERATED_BODY()

public:
	AZombieEscapeProjectile();
    
    virtual void Tick(float DeltaSeconds) override;
	void SetRange(float InRange);
	void SetDirection(const FVector& InDirection);

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnProjectileHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere)
	USphereComponent* CollisionComponent;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* VisualMesh;

	UPROPERTY(VisibleAnywhere)
	UProjectileMovementComponent* ProjectileMovement;

	float TravelRange;
	FVector StartLocation;
};