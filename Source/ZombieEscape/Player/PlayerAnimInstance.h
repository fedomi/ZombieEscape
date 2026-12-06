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
 *   Arm layer:  while firing a one-handed weapon, the weapon arm takes the raised aim pose. Its root
 *               bone is oriented in component space, so the arm points forward whatever the torso does.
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
	void RefreshMasks(const FBoneContainer& Bones);
	void ApplyArmLayer(FPoseContext& Output);

	/** Per compact bone: whether it is one of RootNames or below one of them. */
	static void BuildChainMask(const FBoneContainer& Bones, const TArray<FName>& RootNames, TArray<bool>& OutMask);

	// Copied from the instance on the game thread.
	TObjectPtr<const UBlendSpace> BaseLocomotion;
	TObjectPtr<const UAnimSequence> JogForward;
	TObjectPtr<const UAnimSequence> JogBackward;
	TObjectPtr<const UAnimSequence> JogLeft;
	TObjectPtr<const UAnimSequence> JogRight;
	TArray<FName> LegRootBones;
	TObjectPtr<const UAnimSequence> ArmRaisedPose;
	FName ArmRootBone;
	float ArmWeight = 0.f;
	float LegAnimSpeed = 375.f;
	float LegBlendInSpeed = 150.f;
	float Speed = 0.f;
	float Direction = 0.f;

	// Worker thread state.
	float BasePhase = 0.f;
	float LegPhase = 0.f;
	float ArmPhase = 0.f;
	TArray<bool> LegMask;
	TArray<bool> ArmMask;
	uint16 MaskSerial = MAX_uint16;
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

	/** 0-1 blend of the raised weapon arm (1 while firing a weapon with bRaiseArmWhenFiring). */
	UFUNCTION(BlueprintPure, Category = "Animation")
	float GetArmRaiseWeight() const { return ArmWeight; }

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

	/** Pose with the weapon arm raised and pointing forward. Only the ArmRootBone chain is used. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Arm")
	TObjectPtr<UAnimSequence> ArmRaisedPose;

	/** First bone of the weapon arm (the weapon hangs from the right hand). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Arm")
	FName ArmRootBone = TEXT("clavicle_r");

	/** Seconds to raise or lower the arm. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Arm", meta = (ClampMin = "0"))
	float ArmBlendTime = 0.1f;

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	/** Whether the owner is firing a weapon that raises the arm. */
	bool ShouldRaiseArm() const;

	float Speed = 0.f;
	float Direction = 0.f;
	float ArmWeight = 0.f;
};
