// Copyright Epic Games, Inc. All Rights Reserved.

#include "Player/PlayerAnimInstance.h"

#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "AnimationRuntime.h"
#include "GameFramework/Pawn.h"
#include "Player/ZombieEscapeCharacter.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/WeaponBase.h"
#include "Weapons/WeaponData.h"
#include "Weapons/WeaponInventoryComponent.h"

namespace
{
	float GetLength(const UAnimSequence* Animation)
	{
		return Animation ? FMath::Max(Animation->GetPlayLength(), KINDA_SMALL_NUMBER) : 1.f;
	}

	float WrapPhase(float Phase)
	{
		return FMath::Fmod(FMath::Fmod(Phase, 1.f) + 1.f, 1.f);
	}
}

bool FMeleeSwingCurves::Evaluate(float Time, float WindupTime, float StrikeTime, float RecoverTime, float ArmPitch,
	float ArmYawRight, float ArmYawLeft, float SpineYaw, float& OutArmPitch, float& OutArmYaw, float& OutSpineYaw)
{
	WindupTime = FMath::Max(WindupTime, 0.f);
	StrikeTime = FMath::Max(StrikeTime, KINDA_SMALL_NUMBER);
	RecoverTime = FMath::Max(RecoverTime, KINDA_SMALL_NUMBER);
	if (Time < 0.f || Time > WindupTime + StrikeTime + RecoverTime)
	{
		return false;
	}
	if (Time < WindupTime)
	{
		// Pull back to the right.
		const float Alpha = FMath::InterpEaseOut(0.f, 1.f, Time / WindupTime, 2.f);
		OutArmPitch = ArmPitch * Alpha;
		OutArmYaw = ArmYawRight * Alpha;
		OutSpineYaw = SpineYaw * Alpha;
		return true;
	}
	if (Time < WindupTime + StrikeTime)
	{
		// Swing across to the left.
		const float Alpha = FMath::InterpEaseIn(0.f, 1.f, (Time - WindupTime) / StrikeTime, 2.f);
		OutArmPitch = ArmPitch;
		OutArmYaw = FMath::Lerp(ArmYawRight, -ArmYawLeft, Alpha);
		OutSpineYaw = FMath::Lerp(SpineYaw, -SpineYaw, Alpha);
		return true;
	}
	// Back to the normal pose.
	const float Alpha = FMath::InterpEaseInOut(0.f, 1.f, (Time - WindupTime - StrikeTime) / RecoverTime, 2.f);
	OutArmPitch = FMath::Lerp(ArmPitch, 0.f, Alpha);
	OutArmYaw = FMath::Lerp(-ArmYawLeft, 0.f, Alpha);
	OutSpineYaw = FMath::Lerp(-SpineYaw, 0.f, Alpha);
	return true;
}

// ---------------------------------------------------------------------------
// Instance (game thread)
// ---------------------------------------------------------------------------

UPlayerAnimInstance::UPlayerAnimInstance()
{
	// Same locomotion the zombies use; the directional jogs come from Epic's Animation Starter Pack.
	static ConstructorHelpers::FObjectFinder<UBlendSpace> IdleRun(TEXT("/Game/PolygonCityZombies/EpicContent/Mannequin/Animations/ThirdPerson_IdleRun_2D.ThirdPerson_IdleRun_2D"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Forward(TEXT("/Game/AnimStarterPack/Jog_Fwd_Rifle.Jog_Fwd_Rifle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Backward(TEXT("/Game/AnimStarterPack/Jog_Bwd_Rifle.Jog_Bwd_Rifle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Left(TEXT("/Game/AnimStarterPack/Jog_Lt_Rifle.Jog_Lt_Rifle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Right(TEXT("/Game/AnimStarterPack/Jog_Rt_Rifle.Jog_Rt_Rifle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> PistolAim(TEXT("/Game/AnimStarterPack/Idle_Pistol.Idle_Pistol"));
	BaseLocomotion = IdleRun.Object;
	JogForward = Forward.Object;
	JogBackward = Backward.Object;
	JogLeft = Left.Object;
	JogRight = Right.Object;
	ArmRaisedPose = PistolAim.Object;

	LegRootBones = { TEXT("thigh_l"), TEXT("thigh_r") };
}

void UPlayerAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	const float TargetArmWeight = ShouldRaiseArm(DeltaSeconds) ? 1.f : 0.f;
	ArmWeight = ArmBlendTime > 0.f
		? FMath::FInterpConstantTo(ArmWeight, TargetArmWeight, DeltaSeconds, 1.f / ArmBlendTime)
		: TargetArmWeight;

	CurrentSwingArmPitch = 0.f;
	CurrentSwingArmYaw = 0.f;
	CurrentSwingSpineYaw = 0.f;
	FMeleeSwingCurves::Evaluate(GetMeleeSwingTime(), SwingWindupTime, SwingStrikeTime, SwingRecoverTime, SwingArmPitch,
		SwingArmYawRight, SwingArmYawLeft, SwingSpineYaw, CurrentSwingArmPitch, CurrentSwingArmYaw, CurrentSwingSpineYaw);

	{
		const AZombieEscapeCharacter* Holder = Cast<AZombieEscapeCharacter>(TryGetPawnOwner());
		const UWeaponInventoryComponent* HeldInventory = Holder ? Holder->GetWeaponInventory() : nullptr;
		bHoldingWeapon = HeldInventory != nullptr && HeldInventory->GetActiveWeapon() != nullptr;
	}

	const APawn* Pawn = TryGetPawnOwner();
	if (Pawn == nullptr)
	{
		Speed = 0.f;
		Direction = 0.f;
		return;
	}

	const FVector Velocity = Pawn->GetVelocity() * FVector(1.f, 1.f, 0.f);
	Speed = Velocity.Size();
	if (Speed > KINDA_SMALL_NUMBER)
	{
		// Actor space: X is where the body faces, Y its right.
		const FVector Local = Pawn->GetActorRotation().UnrotateVector(Velocity);
		Direction = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
	}
}

bool UPlayerAnimInstance::ShouldRaiseArm(float DeltaSeconds)
{
	const AZombieEscapeCharacter* Character = Cast<AZombieEscapeCharacter>(TryGetPawnOwner());
	if (Character == nullptr || Character->IsDead())
	{
		ArmHoldRemaining = 0.f;
		return false;
	}
	const UWeaponInventoryComponent* Inventory = Character->GetWeaponInventory();
	const AWeaponBase* Weapon = Inventory ? Inventory->GetActiveWeapon() : nullptr;
	const UWeaponData* Data = Weapon ? Weapon->GetWeaponData() : nullptr;
	if (Data == nullptr || !Data->bRaiseArmWhenFiring)
	{
		ArmHoldRemaining = 0.f;
		return false;
	}
	// Firing shot by shot (a click or a tap per shot) keeps the arm up between shots instead of dropping it
	// after every click: half raised, the blend between the two poses folds the arm across the chest.
	ArmHoldRemaining = Character->WantsToFire() ? ArmHoldTime : FMath::Max(0.f, ArmHoldRemaining - DeltaSeconds);
	return ArmHoldRemaining > 0.f;
}

float UPlayerAnimInstance::GetMeleeSwingTime() const
{
	const AZombieEscapeCharacter* Character = Cast<AZombieEscapeCharacter>(TryGetPawnOwner());
	if (Character == nullptr || Character->IsDead())
	{
		return -1.f;
	}
	const UWeaponInventoryComponent* Inventory = Character->GetWeaponInventory();
	const AWeaponBase* Weapon = Inventory ? Inventory->GetActiveWeapon() : nullptr;
	const UWeaponData* Data = Weapon ? Weapon->GetWeaponData() : nullptr;
	return (Data != nullptr && Data->FireMode == EWeaponFireMode::Melee) ? Weapon->GetTimeSinceLastFire() : -1.f;
}

FAnimInstanceProxy* UPlayerAnimInstance::CreateAnimInstanceProxy()
{
	return new FPlayerAnimInstanceProxy(this);
}

void UPlayerAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete static_cast<FPlayerAnimInstanceProxy*>(InProxy);
}

// ---------------------------------------------------------------------------
// Proxy (worker thread)
// ---------------------------------------------------------------------------

void FPlayerAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	Super::PreUpdate(InAnimInstance, DeltaSeconds);

	const UPlayerAnimInstance* Instance = CastChecked<UPlayerAnimInstance>(InAnimInstance);
	BaseLocomotion = Instance->BaseLocomotion;
	JogForward = Instance->JogForward;
	JogBackward = Instance->JogBackward;
	JogLeft = Instance->JogLeft;
	JogRight = Instance->JogRight;
	if (LegRootBones != Instance->LegRootBones || ArmRootBone != Instance->ArmRootBone)
	{
		LegRootBones = Instance->LegRootBones;
		ArmRootBone = Instance->ArmRootBone;
		MaskSerial = MAX_uint16; // Rebuild the masks.
	}
	ArmRaisedPose = Instance->ArmRaisedPose;
	ArmWeight = Instance->ArmWeight;
	AimUpperArmBone = Instance->AimUpperArmBone;
	AimHandBone = Instance->AimHandBone;
	AimHandBarrelAxis = Instance->AimHandBarrelAxis;
	AimForwardAxis = Instance->AimForwardAxis;
	SwingArmBone = Instance->SwingArmBone;
	SwingSpineBone = Instance->SwingSpineBone;
	SwingArmPitch = Instance->CurrentSwingArmPitch;
	SwingArmYaw = Instance->CurrentSwingArmYaw;
	SwingSpineYaw = Instance->CurrentSwingSpineYaw;
	bGrip = Instance->bHoldingWeapon;
	GripFingerBones = Instance->GripFingerBones;
	GripFingerAngles = Instance->GripFingerAngles;
	GripCurlAxis = Instance->GripCurlAxis;
	GripThumbBone = Instance->GripThumbBone;
	GripThumbAngle = Instance->GripThumbAngle;
	GripThumbAxis = Instance->GripThumbAxis;
	bForwardUsesBaseLocomotion = Instance->bForwardUsesBaseLocomotion;
	BaseLeftFootPlant = Instance->BaseLeftFootPlant;
	JogLeftFootPlant = Instance->JogLeftFootPlant;
	JogCyclesPerLoop = Instance->JogCyclesPerLoop;
	LegBlendInSpeed = Instance->LegBlendInSpeed;
	Speed = Instance->Speed;
	Direction = Instance->Direction;
}

void FPlayerAnimInstanceProxy::Update(float DeltaSeconds)
{
	// Base layer: shared normalized time, like a blend space without sync markers.
	FBaseSample A, B;
	GetBaseSamples(A, B);
	const float BaseRate = (A.Animation ? A.Weight * A.RateScale / GetLength(A.Animation) : 0.f)
		+ (B.Animation ? B.Weight * B.RateScale / GetLength(B.Animation) : 0.f);
	BasePhase = WrapPhase(BasePhase + BaseRate * DeltaSeconds);

	// Leg layer: the jogs (synchronized with each other) follow the base cycle, left foot plants aligned,
	// so blending them with the base legs never crosses the feet.
	LegPhase = WrapPhase(JogLeftFootPlant + (BasePhase - BaseLeftFootPlant) / FMath::Max(1, JogCyclesPerLoop));

	// Arm layer: the aim pose's own idle cycle (breathing).
	ArmPhase = WrapPhase(ArmPhase + DeltaSeconds / GetLength(ArmRaisedPose));
}

bool FPlayerAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	FBaseSample A, B;
	GetBaseSamples(A, B);
	if (A.Animation == nullptr)
	{
		Output.ResetToRefPose();
		return true;
	}

	// Base pose (whole body).
	if (B.Animation != nullptr && B.Weight > 0.f)
	{
		FPoseContext PoseA(this);
		FPoseContext PoseB(this);
		SampleAt(A.Animation, BasePhase, PoseA);
		SampleAt(B.Animation, BasePhase, PoseB);
		FAnimationPoseData DataA(PoseA), DataB(PoseB), OutData(Output);
		FAnimationRuntime::BlendTwoPosesTogether(DataA, DataB, A.Weight, OutData);
	}
	else
	{
		SampleAt(A.Animation, BasePhase, Output);
	}

	// Directional legs on top.
	const UAnimSequence* LegA = nullptr;
	const UAnimSequence* LegB = nullptr;
	float WeightA = 1.f;
	float BaseShare = 0.f;
	GetLegSamples(LegA, LegB, WeightA, BaseShare);
	const float LegWeight = FMath::Clamp(Speed / LegBlendInSpeed, 0.f, 1.f) * (1.f - BaseShare);
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	RefreshMasks(Bones);
	if (LegWeight <= 0.f || LegA == nullptr)
	{
		ApplyArmLayer(Output);
		ApplySwingLayer(Output);
		ApplyGripLayer(Output);
		return true;
	}

	FPoseContext Legs(this);
	if (LegB != nullptr && WeightA < 1.f)
	{
		FPoseContext LegPoseA(this);
		FPoseContext LegPoseB(this);
		SampleAt(LegA, LegPhase, LegPoseA);
		SampleAt(LegB, LegPhase, LegPoseB);
		FAnimationPoseData DataA(LegPoseA), DataB(LegPoseB), OutData(Legs);
		FAnimationRuntime::BlendTwoPosesTogether(DataA, DataB, WeightA, OutData);
	}
	else
	{
		SampleAt(LegA, LegPhase, Legs);
	}

	for (const FCompactPoseBoneIndex Index : Output.Pose.ForEachBoneIndex())
	{
		if (LegMask.IsValidIndex(Index.GetInt()) && LegMask[Index.GetInt()])
		{
			Output.Pose[Index].Blend(Output.Pose[Index], Legs.Pose[Index], LegWeight);
		}
	}

	ApplyArmLayer(Output);
	ApplySwingLayer(Output);
	ApplyGripLayer(Output);
	return true;
}

void FPlayerAnimInstanceProxy::ApplyGripLayer(FPoseContext& Output)
{
	// The raised aim pose brings its own pistol grip: curling on top of it folds the fingers back over the
	// knuckles, so the curl fades out as the arm rises.
	const float GripWeight = bGrip ? 1.f - FMath::Clamp(ArmWeight, 0.f, 1.f) : 0.f;
	if (GripWeight <= 0.f)
	{
		return;
	}
	// Local curl on top of whatever the layers below did: the fingers close around the grip.
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	auto Curl = [&](const FName& Name, const FVector& Axis, float Degrees)
	{
		const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(Name);
		if (MeshIndex == INDEX_NONE || Axis.IsNearlyZero())
		{
			return;
		}
		const FCompactPoseBoneIndex Index = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
		if (Index.GetInt() == INDEX_NONE)
		{
			return;
		}
		FTransform& Bone = Output.Pose[Index];
		Bone.SetRotation((Bone.GetRotation() * FQuat(Axis.GetSafeNormal(), FMath::DegreesToRadians(Degrees * GripWeight))).GetNormalized());
	};
	for (int32 Index = 0; Index < GripFingerBones.Num(); ++Index)
	{
		Curl(GripFingerBones[Index], GripCurlAxis, GripFingerAngles.IsValidIndex(Index) ? GripFingerAngles[Index] : 0.f);
	}
	Curl(GripThumbBone, GripThumbAxis, GripThumbAngle);
}

void FPlayerAnimInstanceProxy::ApplySwingLayer(FPoseContext& Output)
{
	if (FMath::IsNearlyZero(SwingArmPitch) && FMath::IsNearlyZero(SwingArmYaw) && FMath::IsNearlyZero(SwingSpineYaw))
	{
		return;
	}
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	auto FindBone = [&Bones](const FName& Name)
	{
		const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(Name);
		return MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
	};

	// Rotations in mesh component space (+Y forward, +Z up, +X the character's left), turned into each bone's
	// local space with its parent's rotation in the unmodified pose.
	FCSPose<FCompactPose> PoseCS;
	PoseCS.InitPose(Output.Pose);
	auto Rotate = [&](const FCompactPoseBoneIndex Index, const FQuat& Delta)
	{
		if (Index.GetInt() == INDEX_NONE)
		{
			return;
		}
		const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Index);
		const FQuat ParentRotation = Parent.GetInt() != INDEX_NONE ? PoseCS.GetComponentSpaceTransform(Parent).GetRotation() : FQuat::Identity;
		FTransform& Bone = Output.Pose[Index];
		Bone.SetRotation((ParentRotation.Inverse() * Delta * ParentRotation * Bone.GetRotation()).GetNormalized());
	};
	// Yaw about +Z turns forward towards -X, i.e. to the character's right. Pitch about +X raises the arm forward.
	const FQuat Yaw(FVector::UpVector, FMath::DegreesToRadians(SwingArmYaw));
	const FQuat Pitch(FVector::ForwardVector, FMath::DegreesToRadians(SwingArmPitch));
	Rotate(FindBone(SwingSpineBone), FQuat(FVector::UpVector, FMath::DegreesToRadians(SwingSpineYaw)));
	Rotate(FindBone(SwingArmBone), Yaw * Pitch);
}

void FPlayerAnimInstanceProxy::ApplyArmLayer(FPoseContext& Output)
{
	if (ArmWeight <= 0.f || ArmRaisedPose == nullptr)
	{
		return;
	}

	FPoseContext Arm(this);
	SampleAt(ArmRaisedPose, ArmPhase, Arm);

	// Root of the arm: same component-space rotation as in the aim pose, so the arm points forward
	// even when the base animation leans or twists the spine.
	FCSPose<FCompactPose> OutputCS;
	FCSPose<FCompactPose> ArmCS;
	OutputCS.InitPose(Output.Pose);
	ArmCS.InitPose(Arm.Pose);

	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	for (const FCompactPoseBoneIndex Index : Output.Pose.ForEachBoneIndex())
	{
		if (!ArmMask.IsValidIndex(Index.GetInt()) || !ArmMask[Index.GetInt()])
		{
			continue;
		}
		const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Index);
		const bool bIsChainRoot = Parent.GetInt() == INDEX_NONE || !ArmMask[Parent.GetInt()];
		if (bIsChainRoot && Parent.GetInt() != INDEX_NONE)
		{
			const FQuat ParentRotation = OutputCS.GetComponentSpaceTransform(Parent).GetRotation();
			const FQuat TargetRotation = ParentRotation.Inverse() * ArmCS.GetComponentSpaceTransform(Index).GetRotation();
			FTransform& Bone = Output.Pose[Index];
			Bone.SetRotation(FQuat::Slerp(Bone.GetRotation(), TargetRotation, ArmWeight).GetNormalized());
		}
		else
		{
			Output.Pose[Index].Blend(Output.Pose[Index], Arm.Pose[Index], ArmWeight);
		}
	}

	AlignAimArm(Output);
}

void FPlayerAnimInstanceProxy::AlignAimArm(FPoseContext& Output)
{
	// The aim pose comes from a bladed stance (torso turned, elbow bent, hand in front of the chest). On the
	// square torso of the locomotion the forearm then crosses inwards and, seen from the top-down camera, the
	// wrist looks broken. Stretch the arm straight ahead, bone by bone, then turn the hand so the barrel follows.
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	auto FindBone = [&Bones](const FName& Name)
	{
		const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(Name);
		return MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
	};
	const FCompactPoseBoneIndex Hand = FindBone(AimHandBone);
	const FCompactPoseBoneIndex UpperArm = FindBone(AimUpperArmBone);
	if (Hand.GetInt() == INDEX_NONE || UpperArm.GetInt() == INDEX_NONE || AimForwardAxis.IsNearlyZero() || AimHandBarrelAxis.IsNearlyZero())
	{
		return;
	}

	// Upper arm down to the hand's parent, in that order (each one carries the rest of the chain).
	TArray<FCompactPoseBoneIndex, TInlineAllocator<4>> Chain;
	for (FCompactPoseBoneIndex Bone = Bones.GetParentBoneIndex(Hand); Bone.GetInt() != INDEX_NONE; Bone = Bones.GetParentBoneIndex(Bone))
	{
		Chain.Insert(Bone, 0);
		if (Bone == UpperArm)
		{
			break;
		}
	}
	if (Chain.Num() == 0 || Chain[0] != UpperArm)
	{
		return;
	}
	Chain.Add(Hand);

	const FVector Forward = AimForwardAxis.GetSafeNormal();
	auto Turn = [&](const FCompactPoseBoneIndex Bone, const FVector& CurrentDirection)
	{
		FCSPose<FCompactPose> PoseCS;
		PoseCS.InitPose(Output.Pose);
		const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Bone);
		const FQuat ParentRotation = Parent.GetInt() != INDEX_NONE ? PoseCS.GetComponentSpaceTransform(Parent).GetRotation() : FQuat::Identity;
		const FQuat Delta = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(CurrentDirection, Forward), ArmWeight);
		Output.Pose[Bone].SetRotation((ParentRotation.Inverse() * Delta * PoseCS.GetComponentSpaceTransform(Bone).GetRotation()).GetNormalized());
	};
	for (int32 Index = 0; Index + 1 < Chain.Num(); ++Index)
	{
		FCSPose<FCompactPose> PoseCS;
		PoseCS.InitPose(Output.Pose);
		const FVector BoneDirection = PoseCS.GetComponentSpaceTransform(Chain[Index + 1]).GetLocation()
			- PoseCS.GetComponentSpaceTransform(Chain[Index]).GetLocation();
		if (!BoneDirection.IsNearlyZero())
		{
			Turn(Chain[Index], BoneDirection.GetSafeNormal());
		}
	}
	FCSPose<FCompactPose> PoseCS;
	PoseCS.InitPose(Output.Pose);
	Turn(Hand, PoseCS.GetComponentSpaceTransform(Hand).GetRotation().RotateVector(AimHandBarrelAxis.GetSafeNormal()));
}

void FPlayerAnimInstanceProxy::GetBaseSamples(FBaseSample& OutA, FBaseSample& OutB) const
{
	OutA = FBaseSample();
	OutB = FBaseSample();
	if (BaseLocomotion == nullptr)
	{
		return;
	}

	// Closest samples below and above the current speed.
	const FBlendSample* Below = nullptr;
	const FBlendSample* Above = nullptr;
	for (const FBlendSample& Sample : BaseLocomotion->GetBlendSamples())
	{
		if (Sample.Animation == nullptr)
		{
			continue;
		}
		const float X = Sample.SampleValue.X;
		if (X <= Speed && (Below == nullptr || X > Below->SampleValue.X))
		{
			Below = &Sample;
		}
		if (X >= Speed && (Above == nullptr || X < Above->SampleValue.X))
		{
			Above = &Sample;
		}
	}

	const FBlendSample* First = Below ? Below : Above;
	const FBlendSample* Second = (Below && Above && Below != Above) ? Above : nullptr;
	if (First == nullptr)
	{
		return;
	}
	OutA.Animation = First->Animation;
	OutA.RateScale = First->RateScale;
	OutA.Weight = 1.f;
	if (Second != nullptr)
	{
		const float Alpha = FMath::GetRangePct(First->SampleValue.X, Second->SampleValue.X, Speed);
		OutA.Weight = 1.f - Alpha;
		OutB.Animation = Second->Animation;
		OutB.RateScale = Second->RateScale;
		OutB.Weight = Alpha;
	}
}

void FPlayerAnimInstanceProxy::GetLegSamples(const UAnimSequence*& OutA, const UAnimSequence*& OutB, float& OutWeightA,
	float& OutBaseShare) const
{
	// Forward 0, right 90, backward 180, left 270: the two neighbours of the angle, linearly.
	const UAnimSequence* Cardinals[4] = { JogForward, JogRight, JogBackward, JogLeft };
	const float Angle = FMath::Fmod(Direction + 360.f, 360.f);
	const int32 Lower = FMath::Clamp(FMath::FloorToInt(Angle / 90.f), 0, 3);
	const int32 Upper = (Lower + 1) % 4;
	const float Alpha = (Angle - Lower * 90.f) / 90.f;

	OutA = Cardinals[Lower];
	OutB = Cardinals[Upper];
	OutWeightA = 1.f - Alpha;
	OutBaseShare = 0.f;

	// Forward belongs to the base run: its share fades the jog layer out instead of blending JogForward in.
	if (bForwardUsesBaseLocomotion && (Lower == 0 || Upper == 0))
	{
		OutBaseShare = (Lower == 0) ? OutWeightA : Alpha;
		OutA = (Lower == 0) ? OutB : OutA;
		OutB = nullptr;
		OutWeightA = 1.f;
		return;
	}
	if (OutA == nullptr)
	{
		OutA = OutB;
		OutB = nullptr;
		OutWeightA = 1.f;
	}
	else if (OutB == nullptr)
	{
		OutWeightA = 1.f;
	}
}

void FPlayerAnimInstanceProxy::SampleAt(const UAnimSequence* Animation, float NormalizedTime, FPoseContext& OutPose) const
{
	FAnimationPoseData PoseData(OutPose);
	Animation->GetAnimationPose(PoseData, FAnimExtractContext(double(NormalizedTime * Animation->GetPlayLength())));
}

void FPlayerAnimInstanceProxy::RefreshMasks(const FBoneContainer& Bones)
{
	if (MaskSerial == Bones.GetSerialNumber() && LegMask.Num() == Bones.GetCompactPoseNumBones())
	{
		return;
	}
	MaskSerial = Bones.GetSerialNumber();
	BuildChainMask(Bones, LegRootBones, LegMask);
	BuildChainMask(Bones, { ArmRootBone }, ArmMask);
}

void FPlayerAnimInstanceProxy::BuildChainMask(const FBoneContainer& Bones, const TArray<FName>& RootNames, TArray<bool>& OutMask)
{
	// Compact pose bones are sorted parents first, so a bone inherits its parent's flag.
	const FReferenceSkeleton& RefSkeleton = Bones.GetReferenceSkeleton();
	const int32 NumBones = Bones.GetCompactPoseNumBones();
	OutMask.Init(false, NumBones);
	for (int32 Index = 0; Index < NumBones; ++Index)
	{
		const FCompactPoseBoneIndex CompactIndex(Index);
		const FName BoneName = RefSkeleton.GetBoneName(Bones.MakeMeshPoseIndex(CompactIndex).GetInt());
		const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(CompactIndex);
		OutMask[Index] = RootNames.Contains(BoneName) || (Parent.GetInt() != INDEX_NONE && OutMask[Parent.GetInt()]);
	}
}
