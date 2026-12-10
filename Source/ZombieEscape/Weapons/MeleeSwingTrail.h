// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MeleeSwingTrail.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Trail of small air puffs left by a melee swing along its maximum reach: one puff after another from the right
 * edge of the arc to the left (the direction the bat swings), each popping up and shrinking away. Unlit, so the
 * toon post-process keeps its colour. Destroys itself when the last puff is gone.
 */
UCLASS(NotBlueprintable)
class ZOMBIEESCAPE_API AMeleeSwingTrail : public AActor
{
	GENERATED_BODY()

public:
	AMeleeSwingTrail();

	/** Lays the puffs on the arc of ArcAngle degrees centred on Direction, Reach cm from the actor. Call once after spawning. */
	void Start(const FVector& Direction, float Reach, float ArcAngle);

	virtual void Tick(float DeltaSeconds) override;

protected:
	/** Puffs on the arc. */
	UPROPERTY(EditDefaultsOnly, Category = "Trail", meta = (ClampMin = "2"))
	int32 PuffCount = 11;

	/** Seconds between two puffs (the trail sweeps across the arc in PuffCount * this). */
	UPROPERTY(EditDefaultsOnly, Category = "Trail", meta = (ClampMin = "0"))
	float PuffInterval = 0.012f;

	/** Life of each puff. */
	UPROPERTY(EditDefaultsOnly, Category = "Trail", meta = (ClampMin = "0.05"))
	float PuffLifetime = 0.28f;

	/** Puff diameter at its largest, cm (random between X and Y). */
	UPROPERTY(EditDefaultsOnly, Category = "Trail")
	FVector2D PuffSize = FVector2D(14.f, 24.f);

	/** How far each puff drifts outwards while it lives, cm. */
	UPROPERTY(EditDefaultsOnly, Category = "Trail")
	float PuffDrift = 25.f;

	/** Height of the trail above the wielder's origin, cm. */
	UPROPERTY(EditDefaultsOnly, Category = "Trail")
	float Height = 10.f;

	UPROPERTY(EditDefaultsOnly, Category = "Trail")
	FLinearColor PuffColor = FLinearColor(0.85f, 0.88f, 0.92f);

	/** Unlit material with a "Color" parameter (M_CoinGlow). */
	UPROPERTY(EditDefaultsOnly, Category = "Trail")
	TObjectPtr<UMaterialInterface> PuffMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Trail")
	TObjectPtr<UStaticMesh> PuffMesh;

private:
	struct FPuff
	{
		FVector Start;
		FVector Drift;
		float Delay = 0.f;
		float Size = 1.f;
	};

	TArray<FPuff> Puffs;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PuffComponents;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PuffInstance;

	float Elapsed = 0.f;
};
