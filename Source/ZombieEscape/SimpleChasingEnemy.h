// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ZombieEscapeEnemyBase.h"
#include "SimpleChasingEnemy.generated.h"

UCLASS(Blueprintable)
class ZOMBIEESCAPE_API ASimpleChasingEnemy : public AZombieEscapeEnemyBase
{
	GENERATED_BODY()

public:
	ASimpleChasingEnemy();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnContactBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnContactEnd(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	void ChasePlayer();
	void TryDealContactDamage();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Combat, meta = (AllowPrivateAccess = "true"))
	float ContactDamage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Combat, meta = (AllowPrivateAccess = "true"))
	float ContactDamageInterval;

	TWeakObjectPtr<AActor> ContactTarget;
	float NextContactDamageTime;
};