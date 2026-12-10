// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "StatusEffectComponent.generated.h"

class UStatusEffectComponent;

/** One secondary effect carried by a weapon or projectile (fire, poison, knockback...). */
USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FStatusEffectSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	TSubclassOf<UStatusEffectComponent> EffectClass;

	/** Seconds the effect lasts. Instant effects (knockback) ignore it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0"))
	float Duration = 3.f;

	/** Effect strength: damage per second for fire/poison, impulse for knockback. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0"))
	float Magnitude = 5.f;

	/** Probability (0-1) of applying the effect on each hit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0", ClampMax = "1"))
	float Chance = 1.f;
};

/**
 * Base class of secondary effects. Effects are components added at runtime to the actor that was hit,
 * so any actor (zombie or player) can burn, be poisoned or pushed without knowing about weapons.
 * Applying an effect of a class already present refreshes it instead of stacking.
 */
UCLASS(Abstract, Blueprintable, ClassGroup = (Combat))
class ZOMBIEESCAPE_API UStatusEffectComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UStatusEffectComponent();

	/** Adds (or refreshes) the effect described by Spec on Target. Returns the effect, or null if not applied. */
	static UStatusEffectComponent* ApplyStatusEffect(AActor* Target, const FStatusEffectSpec& Spec, AActor* Causer,
		AController* InstigatorController, const FVector& HitDirection);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintPure, Category = "Effect")
	float GetRemainingTime() const { return FMath::Max(0.f, Duration - Elapsed); }

	/**
	 * Colours the target while it suffers a coloured effect (poison green, burn red) by writing the effect's
	 * custom stencil on all its meshes; the toon post-process tints those pixels. Called on apply and removal.
	 */
	static void RefreshStatusTint(AActor* Target);

	/** Custom stencil value that tints the victim (0 = no tint). */
	virtual int32 GetStatusTintStencil() const { return 0; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Called when the effect starts. */
	virtual void OnEffectApplied() {}

	/** Called again when the same effect hits an actor that already has it. */
	virtual void OnEffectRefreshed(const FStatusEffectSpec& Spec);

	/** Called every TickInterval seconds while active. */
	virtual void OnEffectTick(float Interval) {}

	/** Called once when the effect ends or the owner is destroyed. */
	virtual void OnEffectRemoved() {}

	void RemoveEffect();

	/** Seconds between OnEffectTick calls. */
	UPROPERTY(EditDefaultsOnly, Category = "Effect")
	float TickInterval = 0.5f;

	float Duration = 0.f;
	float Magnitude = 0.f;
	float Elapsed = 0.f;
	FVector HitDirection = FVector::ZeroVector;

	TWeakObjectPtr<AActor> Causer;
	TWeakObjectPtr<AController> InstigatorController;

private:
	float TickAccumulator = 0.f;
	bool bRemoved = false;
};

/** Damage over time. */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent, DisplayName = "Burn (Fuego)"))
class ZOMBIEESCAPE_API UBurnStatusEffect : public UStatusEffectComponent
{
	GENERATED_BODY()

public:
	/** Red tint (stencil 2 in M_PP_Toon). */
	virtual int32 GetStatusTintStencil() const override { return 2; }

protected:
	virtual void OnEffectTick(float Interval) override;
};

/** Weaker damage over time that also slows the victim. */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent, DisplayName = "Poison (Veneno)"))
class ZOMBIEESCAPE_API UPoisonStatusEffect : public UStatusEffectComponent
{
	GENERATED_BODY()

public:
	/** Green tint (stencil 1 in M_PP_Toon). */
	virtual int32 GetStatusTintStencil() const override { return 1; }

protected:
	virtual void OnEffectApplied() override;
	virtual void OnEffectTick(float Interval) override;
	virtual void OnEffectRemoved() override;

	/** Fraction of the walk speed kept while poisoned. */
	UPROPERTY(EditDefaultsOnly, Category = "Effect", meta = (ClampMin = "0.1", ClampMax = "1"))
	float SpeedMultiplier = 0.6f;

private:
	float OriginalWalkSpeed = 0.f;
};

/** Instant push away from the hit direction. Magnitude is the launch speed (cm/s). */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent, DisplayName = "Knockback (Empuje)"))
class ZOMBIEESCAPE_API UKnockbackStatusEffect : public UStatusEffectComponent
{
	GENERATED_BODY()

protected:
	virtual void OnEffectApplied() override;
	virtual void OnEffectRefreshed(const FStatusEffectSpec& Spec) override;

private:
	void Push();
};
