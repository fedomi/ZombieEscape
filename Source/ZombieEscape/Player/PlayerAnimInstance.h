// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "PlayerAnimInstance.generated.h"

class UAnimSequence;
class UBlendSpace;
class UPlayerAnimInstance;

/**
 * Worker-thread side of UPlayerAnimInstance: builds the pose without an anim graph.
 *   Base layer: the idle/walk/run blend space, by speed (whole body).
 *   Leg layer:  four directional jogs blended by the movement angle relative to the facing,
 *               copied over the legs only, so the arms keep holding the weapon.
 */
USTRUCT()
struct FPlayerAnimInstanceProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FPlayerAnimInstanceProxy() = default;
	explicit FPlayerAnimInstanceProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

protected:
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void Update(float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	struct FBaseSample
	{
		const UAnimSequence* Animation = nullptr;
		float Weight = 0.f;
		float RateScale = 1.f;
	};

	/** The two blend space samples around Speed (1D, linear). */
	void GetBaseSamples(FBaseSample& OutA, FBaseSample& OutB) const;

	/** The two directional jogs around Direction, and the weight of the first one. */
	void GetLegSamples(const UAnimSequence*& OutA, const UAnimSequence*& OutB, float& OutWeightA) const;

	void SampleAt(const UAnimSequence* Animation, float NormalizedTime, FPoseContext& OutPose) const;
	void RefreshLegMask(const FBoneContainer& Bones);

	// Copied from the instance on the game thread.
	TObjectPtr<const UBlendSpace> BaseLocomotion;
	TObjectPtr<const UAnimSequence> JogForward;
	TObjectPtr<const UAnimSequence> JogBackward;
	TObjectPtr<const UAnimSequence> JogLeft;
	TObjectPtr<const UAnimSequence> JogRight;
	TArray<FName> LegRootBones;
	float LegAnimSpeed = 375.f;
	float LegBlendInSpeed = 150.f;
	float Speed = 0.f;
	float Direction = 0.f;

	// Worker thread state.
	float BasePhase = 0.f;
	float LegPhase = 0.f;
	TArray<bool> LegMask;
	uint16 LegMaskSerial = MAX_uint16;
};

/**
 * Player animation, native (no Animation Blueprint): the legs run in the direction of movement
 * (forward, backward, sideways) while the body faces the aim direction.
 */
UCLASS(Transient, NotBlueprintable)
class ZOMBIEESCAPE_API UPlayerAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

	friend struct FPlayerAnimInstanceProxy;

public:
	UPlayerAnimInstance();

	/** Horizontal speed in cm/s, updated every frame. */
	UFUNCTION(BlueprintPure, Category = "Animation")
	float GetSpeed() const { return Speed; }

	/** Movement angle relative to the facing in degrees: 0 forward, 90 right, -90 left, +-180 backward. */
	UFUNCTION(BlueprintPure, Category = "Animation")
	float GetMoveDirection() const { return Direction; }

	/** Idle / walk / run by speed, for the whole body. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UBlendSpace> BaseLocomotion;

	UPROPERTY(EditDefaultsOnly, Category = "Animation|Legs")
	TObjectPtr<UAnimSequence> JogForward;

	UPROPERTY(EditDefaultsOnly, Category = "Animation|Legs")
	TObjectPtr<UAnimSequence> JogBackward;

	UPROPERTY(EditDefaultsOnly, Category = "Animation|Legs")
	TObjectPtr<UAnimSequence> JogLeft;

	UPROPERTY(EditDefaultsOnly, Category = "Animation|Legs")
	TObjectPtr<UAnimSequence> JogRight;

	/** Bones whose whole chain takes the directional jog pose. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Legs")
	TArray<FName> LegRootBones;

	/** Speed in cm/s at which the jog animations play at rate 1 (feet don't slide). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Legs", meta = (ClampMin = "1"))
	float LegAnimSpeed = 375.f;

	/** Speed in cm/s at which the legs are fully driven by the directional jog (below, they fade to idle). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Legs", meta = (ClampMin = "1"))
	float LegBlendInSpeed = 150.f;

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	float Speed = 0.f;
	float Direction = 0.f;
};
