// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CameraFeedbackComponent.generated.h"

class USpringArmComponent;

/**
 * Lightweight camera juice for the fixed top-down camera, driven by the spring arm's TargetOffset:
 *  - Recoil: the camera is kicked opposite to the shot and springs back.
 *  - Trauma shake: random jitter proportional to trauma^2 that decays over time (hits, explosions).
 */
UCLASS(ClassGroup = (Player), meta = (BlueprintSpawnableComponent))
class ZOMBIEESCAPE_API UCameraFeedbackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCameraFeedbackComponent();

	void SetSpringArm(USpringArmComponent* InArm);

	/** Kicks the camera opposite to ShotDirection. */
	UFUNCTION(BlueprintCallable, Category = "Camera")
	void AddRecoil(const FVector& ShotDirection, float Strength = 1.f);

	/** Adds shake trauma (0-1, accumulates, clamped). */
	UFUNCTION(BlueprintCallable, Category = "Camera")
	void AddTrauma(float Amount);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	/** Camera displacement in cm for a recoil of strength 1. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float RecoilDistance = 14.f;

	/** How fast the recoil returns (1/s). */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float RecoilRecovery = 14.f;

	/** Max shake offset in cm at full trauma. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float MaxShakeOffset = 35.f;

	/** Trauma lost per second. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float TraumaDecay = 1.6f;

private:
	TWeakObjectPtr<USpringArmComponent> SpringArm;
	FVector BaseOffset = FVector::ZeroVector;
	FVector RecoilOffset = FVector::ZeroVector;
	float Trauma = 0.f;
	float NoiseTime = 0.f;
};
