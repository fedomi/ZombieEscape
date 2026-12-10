// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "ZombieAnimInstance.generated.h"

class UAnimSequence;
class UBlendSpace;

/** Pure attack curves of UZombieAnimInstance, kept apart so they can be unit tested. */
struct ZOMBIEESCAPE_API FZombieAttackCurves
{
	/**
	 * Arm pitch (deg, + = raised forward/up) and body lean (deg, + = forward) of an attack Time seconds after it
	 * started. False (outputs untouched) outside the attack: before it, or once the recovery is over.
	 */
	static bool Evaluate(float Time, float Windup, float RecoverTime, float ReachPitch, float WindupPitch, float StrikePitch,
		float LeanBack, float LeanForward, float& OutArmPitch, float& OutLean);
};

/**
 * Worker-thread side of UZombieAnimInstance. Base: the idle/walk/run blend space by speed (as the old
 * ThirdPerson_AnimBP). On top, procedural rotations in component space: both upper arms pitch forward
 * (classic zombie reach) and the spine leans, which together make the attack: arms up and body back while
 * winding up, then a forward lunge with the arms slamming down.
 */
USTRUCT()
struct FZombieAnimInstanceProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FZombieAnimInstanceProxy() = default;
	explicit FZombieAnimInstanceProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

protected:
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void Update(float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	void SampleBase(FPoseContext& Output);
	void RefreshBones(const FBoneContainer& Bones);

	TObjectPtr<const UBlendSpace> BaseLocomotion;
	TArray<FName> ArmBones;
	TArray<FName> SpineBones;
	float Speed = 0.f;
	float ArmPitch = 0.f;
	float Lean = 0.f;

	float BasePhase = 0.f;
	TArray<FCompactPoseBoneIndex> ArmIndices;
	TArray<FCompactPoseBoneIndex> SpineIndices;
	uint16 BoneSerial = MAX_uint16;
};

/**
 * Zombie animation, native (replaces ThirdPerson_AnimBP): locomotion by speed, arms reaching towards the
 * player once it is close, and an attack swing (wind-up, lunge, recovery) timed with the zombie's attack.
 */
UCLASS(Transient, NotBlueprintable)
class ZOMBIEESCAPE_API UZombieAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

	friend struct FZombieAnimInstanceProxy;

public:
	UZombieAnimInstance();

	UFUNCTION(BlueprintPure, Category = "Animation")
	float GetArmPitch() const { return ArmPitch; }

	UFUNCTION(BlueprintPure, Category = "Animation")
	float GetLean() const { return Lean; }

	/** Idle / walk / run by speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UBlendSpace> BaseLocomotion;

	/** Bones pitched forward to reach and swing (the upper arms). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Attack")
	TArray<FName> ArmBones;

	/** Bones sharing the body lean (the spine). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Attack")
	TArray<FName> SpineBones;

	/** Arms start reaching when the player is this far beyond the zombie's attack range (cm). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Attack", meta = (ClampMin = "0"))
	float ReachDistance = 260.f;

	/** Arm pitch while reaching, in degrees (arms hang at 0, point forward at about 80). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Attack")
	float ReachPitch = 70.f;

	/** Arm pitch at the top of the wind-up (arms raised above the head). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Attack")
	float WindupPitch = 125.f;

	/** Arm pitch right after the strike (arms slammed down). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Attack")
	float StrikePitch = 20.f;

	/** Body lean back at the top of the wind-up, degrees. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Attack")
	float LeanBack = 10.f;

	/** Body lean forward on the strike (lunge), degrees. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Attack")
	float LeanForward = 24.f;

	/** Seconds after the strike to return to the reaching pose. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Attack", meta = (ClampMin = "0.05"))
	float RecoverTime = 0.4f;

	/** Seconds to raise or lower the reaching arms. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Attack", meta = (ClampMin = "0"))
	float ReachBlendTime = 0.25f;

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	float Speed = 0.f;
	float ReachWeight = 0.f;
	float ArmPitch = 0.f;
	float Lean = 0.f;
};
