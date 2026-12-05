// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LevelExitPortal.generated.h"

class ADungeonGenerator;
class USphereComponent;
class UStaticMeshComponent;

/** Hole that appears in the boss room once the boss is dead: stepping in descends to the next level. */
UCLASS(Blueprintable)
class ZOMBIEESCAPE_API ALevelExitPortal : public AActor
{
	GENERATED_BODY()

public:
	ALevelExitPortal();

	void SetGenerator(ADungeonGenerator* InGenerator) { Generator = InGenerator; }

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnPortalOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, Category = "Portal")
	TObjectPtr<USphereComponent> Trigger;

	UPROPERTY(VisibleAnywhere, Category = "Portal")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Short delay so the portal can't be used the very frame the boss dies under the player. */
	UPROPERTY(EditAnywhere, Category = "Portal")
	float ArmDelay = 1.f;

private:
	TWeakObjectPtr<ADungeonGenerator> Generator;
	double ArmedTime = 0.0;
	bool bUsed = false;
};
