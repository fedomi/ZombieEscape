// Copyright Epic Games, Inc. All Rights Reserved.

#include "Player/CameraFeedbackComponent.h"

#include "GameFramework/SpringArmComponent.h"

UCameraFeedbackComponent::UCameraFeedbackComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UCameraFeedbackComponent::SetSpringArm(USpringArmComponent* InArm)
{
	SpringArm = InArm;
	// The arm's initial TargetOffset is the framing offset; recoil and shake are added on top of it.
	BaseOffset = InArm ? InArm->TargetOffset : FVector::ZeroVector;
}

void UCameraFeedbackComponent::AddRecoil(const FVector& ShotDirection, float Strength)
{
	const FVector Direction = ShotDirection.GetSafeNormal2D();
	RecoilOffset -= Direction * RecoilDistance * Strength;
	RecoilOffset = RecoilOffset.GetClampedToMaxSize(RecoilDistance * 3.f);
}

void UCameraFeedbackComponent::AddTrauma(float Amount)
{
	Trauma = FMath::Clamp(Trauma + Amount, 0.f, 1.f);
}

void UCameraFeedbackComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	USpringArmComponent* Arm = SpringArm.Get();
	if (Arm == nullptr)
	{
		return;
	}

	RecoilOffset = FMath::VInterpTo(RecoilOffset, FVector::ZeroVector, DeltaTime, RecoilRecovery);
	Trauma = FMath::Max(0.f, Trauma - TraumaDecay * DeltaTime);
	NoiseTime += DeltaTime * 25.f;

	// Smooth noise rather than white noise: reads as a shake, not as flicker.
	const float Shake = Trauma * Trauma * MaxShakeOffset;
	const FVector ShakeOffset(FMath::PerlinNoise1D(NoiseTime) * Shake, FMath::PerlinNoise1D(NoiseTime + 100.f) * Shake, 0.f);

	// TargetOffset is in world space, which suits a camera whose yaw never changes.
	Arm->TargetOffset = BaseOffset + RecoilOffset + ShakeOffset;
}
