// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "PlayerAnimInstance.generated.h"

class UAnimSequence;
class UBlendSpace;
class UPlayerAnimInstance;

/** Melee swing pose over time, kept apart so it can be unit tested. */
struct ZOMBIEESCAPE_API FMeleeSwingCurves
{
	/**
	 * Right arm pitch (deg, + = forward/up), arm yaw and spine yaw (deg, + = towards the right) Time seconds after
	 * a swing: a short wind-up to the right, the swing across to the left, then the return. False outside it.
	 */
	static bool Evaluate(float Time, float WindupTime, float StrikeTime, float RecoverTime, float ArmPitch, float ArmYawRight,
		float ArmYawLeft, float SpineYaw, float& OutArmPitch, float& OutArmYaw, float& OutSpineYaw);
};

/**
 * Worker-thread side of UPlayerAnimInstance: builds the pose without an anim graph.
 *   Base layer: the idle/walk/run blend space, by speed (whole body).
 *   Leg layer:  directional jogs blended by the movement angle relative to the facing, copied over
 *               the legs only, so the arms keep holding the weapon. Running forward keeps the base
 *               run's legs; the jogs fade in towards the sides and the back. Their cycle follows the
 *               base cycle (left foot plants aligned) so the feet stay in step while blending.
 *   Arm layer:  while firing a one-handed weapon, the weapon arm takes the raised aim pose. Its root
 *               bone is oriented in component space, so the arm points forward whatever the torso does;
 *               then the arm is stretched straight ahead and the hand turned so the barrel follows it.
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

	/**
	 * The two directional jogs around Direction and the weight of the first one. OutBaseShare is the part
	 * that belongs to the base run (forward with bForwardUsesBaseLocomotion): the jogs cover the rest.
	 */
	void GetLegSamples(const UAnimSequence*& OutA, const UAnimSequence*& OutB, float& OutWeightA, float& OutBaseShare) const;

	void SampleAt(const UAnimSequence* Animation, float NormalizedTime, FPoseContext& OutPose) const;
	void RefreshMasks(const FBoneContainer& Bones);
	void ApplyArmLayer(FPoseContext& Output);
	/** Points the raised arm and the weapon straight ahead, whatever the torso of the pose below does. */
	void AlignAimArm(FPoseContext& Output);
	void ApplySwingLayer(FPoseContext& Output);
	void ApplyGripLayer(FPoseContext& Output);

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
	FName AimUpperArmBone;
	FName AimHandBone;
	FVector AimHandBarrelAxis = FVector(-1.f, 0.f, 0.f);
	FVector AimForwardAxis = FVector(0.f, 1.f, 0.f);
	float ArmWeight = 0.f;
	FName SwingArmBone;
	FName SwingSpineBone;
	float SwingArmPitch = 0.f;
	float SwingArmYaw = 0.f;
	float SwingSpineYaw = 0.f;
	TArray<FName> GripFingerBones;
	TArray<float> GripFingerAngles;
	FName GripThumbBone;
	float GripThumbAngle = 0.f;
	FVector GripCurlAxis = FVector::ZeroVector;
	FVector GripThumbAxis = FVector::ZeroVector;
	bool bGrip = false;
	bool bForwardUsesBaseLocomotion = true;
	float BaseLeftFootPlant = 0.93f;
	float JogLeftFootPlant = 0.f;
	int32 JogCyclesPerLoop = 2;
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

	/** Running forward, the legs keep the base run (standard stride); JogForward is used otherwise. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Legs")
	bool bForwardUsesBaseLocomotion = true;

	/** Normalized time of the left foot plant in the base walk/run cycle. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Legs", meta = (ClampMin = "0", ClampMax = "1"))
	float BaseLeftFootPlant = 0.93f;

	/** Normalized time of a left foot plant in the jog animations. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Legs", meta = (ClampMin = "0", ClampMax = "1"))
	float JogLeftFootPlant = 0.f;

	/** Full gait cycles (left + right step) in one loop of the jog animations. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Legs", meta = (ClampMin = "1"))
	int32 JogCyclesPerLoop = 2;

	/** Speed in cm/s at which the legs are fully driven by the directional jog (below, they fade to idle). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Legs", meta = (ClampMin = "1"))
	float LegBlendInSpeed = 150.f;

	/** Pose with the weapon arm raised and pointing forward. Only the ArmRootBone chain is used. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Arm")
	TObjectPtr<UAnimSequence> ArmRaisedPose;

	/** First bone of the weapon arm (the weapon hangs from the right hand). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Arm")
	FName ArmRootBone = TEXT("clavicle_r");

	/** First bone of the arm stretched straight ahead (down to AimHandBone) while the arm is raised. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Arm")
	FName AimUpperArmBone = TEXT("upperarm_r");

	/** Hand turned so that the weapon points straight ahead (the weapon hangs from its socket). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Arm")
	FName AimHandBone = TEXT("hand_r");

	/** Weapon barrel in AimHandBone's local space (towards the fingertips on the UE4 mannequin's right hand). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Arm")
	FVector AimHandBarrelAxis = FVector(-1.f, 0.f, 0.f);

	/** Straight ahead in mesh component space (the mannequin faces +Y). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Arm")
	FVector AimForwardAxis = FVector(0.f, 1.f, 0.f);

	/** Seconds to raise or lower the arm. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Arm", meta = (ClampMin = "0"))
	float ArmBlendTime = 0.1f;

	/** Seconds the arm stays raised after the fire button is released, so firing shot by shot keeps it up. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Arm", meta = (ClampMin = "0"))
	float ArmHoldTime = 0.8f;

	// --- Melee swing (bat): procedural, played every time a melee weapon swings ---

	UPROPERTY(EditDefaultsOnly, Category = "Animation|Swing")
	FName SwingArmBone = TEXT("upperarm_r");

	UPROPERTY(EditDefaultsOnly, Category = "Animation|Swing")
	FName SwingSpineBone = TEXT("spine_03");

	/** Seconds to pull the bat back to the right. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Swing", meta = (ClampMin = "0"))
	float SwingWindupTime = 0.06f;

	/** Seconds of the swing across the body. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Swing", meta = (ClampMin = "0.01"))
	float SwingStrikeTime = 0.14f;

	/** Seconds to return to the normal pose. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Swing", meta = (ClampMin = "0.01"))
	float SwingRecoverTime = 0.25f;

	/** Arm raised forward while swinging (deg; it hangs at 0). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Swing")
	float SwingArmPitch = 75.f;

	/** Arm turned to the right at the end of the wind-up (deg). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Swing")
	float SwingArmYawRight = 55.f;

	/** Arm turned to the left at the end of the swing (deg). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Swing")
	float SwingArmYawLeft = 70.f;

	/** Torso twist that follows the arm (deg). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Swing")
	float SwingSpineYaw = 25.f;

	// --- Grip: the right hand closes into a fist around the held weapon's grip ---

	/** Right-hand finger bones curled while a weapon is held, in chain order (each chain: _01, _02, _03). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Grip")
	TArray<FName> GripFingerBones = { TEXT("index_01_r"), TEXT("index_02_r"), TEXT("index_03_r"),
		TEXT("middle_01_r"), TEXT("middle_02_r"), TEXT("middle_03_r") };

	/** Curl of each bone of GripFingerBones (degrees about GripCurlAxis in the bone's local space). Fades out with the raised arm, whose aim pose has its own grip. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Grip")
	TArray<float> GripFingerAngles = { 70.f, 80.f, 50.f, 70.f, 80.f, 50.f };

	/** Local axis the finger joints bend around (-Z closes the hand on the UE4 mannequin rig; checked in game). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Grip")
	FVector GripCurlAxis = FVector(0.f, 0.f, -1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Animation|Grip")
	FName GripThumbBone = TEXT("thumb_02_r");

	/** The thumb stays along the grip by default (0). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Grip")
	float GripThumbAngle = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "Animation|Grip")
	FVector GripThumbAxis = FVector(0.f, 0.f, 1.f);

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	/** Whether the arm should be raised: firing a weapon that raises it, or less than ArmHoldTime since that. */
	bool ShouldRaiseArm(float DeltaSeconds);

	/** Seconds the arm stays raised after the last moment the owner wanted to fire. */
	float ArmHoldRemaining = 0.f;

	/** Seconds since the active melee weapon swung (negative: no melee weapon or no swing). */
	float GetMeleeSwingTime() const;

	float CurrentSwingArmPitch = 0.f;
	float CurrentSwingArmYaw = 0.f;
	float CurrentSwingSpineYaw = 0.f;
	bool bHoldingWeapon = false;

	float Speed = 0.f;
	float Direction = 0.f;
	float ArmWeight = 0.f;
};
