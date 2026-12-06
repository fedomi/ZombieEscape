// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Weapons/ZombieEscapeProjectile.h"
#include "FlameProjectile.generated.h"

class UMaterialInterface;

/**
 * Flamethrower shot: a low-poly flame (Blender model, orange shell and yellow core) instead of a ball.
 * It trails behind its direction of travel, grows as it flies and flickers in size and roll.
 */
UCLASS()
class ZOMBIEESCAPE_API AFlameProjectile : public AZombieEscapeProjectile
{
	GENERATED_BODY()

public:
	AFlameProjectile();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void ApplyVisuals() override;

	/** Unlit material on both slots of the flame mesh, so the toon post-process keeps it bright. */
	UPROPERTY(EditDefaultsOnly, Category = "Flame")
	TObjectPtr<UMaterialInterface> FlameMaterial;

	/** Outer flame colour (slot 0). Values over 1 get tonemapped towards yellow-white. */
	UPROPERTY(EditDefaultsOnly, Category = "Flame")
	FLinearColor OuterColor = FLinearColor(1.f, 0.22f, 0.01f);

	/** Hot core colour (slot 1). */
	UPROPERTY(EditDefaultsOnly, Category = "Flame")
	FLinearColor CoreColor = FLinearColor(1.f, 0.75f, 0.08f);

	/** Size multiplier at the muzzle and at max range: flames spread out as they fly. */
	UPROPERTY(EditDefaultsOnly, Category = "Flame", meta = (ClampMin = "0.01"))
	float StartScale = 0.6f;

	UPROPERTY(EditDefaultsOnly, Category = "Flame", meta = (ClampMin = "0.01"))
	float EndScale = 1.4f;

	/** How much the size pulses (0.15 = +-15 %), and how fast. */
	UPROPERTY(EditDefaultsOnly, Category = "Flame", meta = (ClampMin = "0"))
	float FlickerAmount = 0.15f;

	UPROPERTY(EditDefaultsOnly, Category = "Flame", meta = (ClampMin = "0"))
	float FlickerSpeed = 25.f;

	/** Degrees per second the flame rolls around its direction of travel. */
	UPROPERTY(EditDefaultsOnly, Category = "Flame")
	float RollSpeed = 360.f;

private:
	void UpdateScale();

	float BaseScale = 1.f;
	float FlickerPhase = 0.f;
};
