// Copyright Epic Games, Inc. All Rights Reserved.

#include "Player/PlayerAnimInstance.h"

#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "AnimationRuntime.h"
#include "GameFramework/Pawn.h"
#include "UObject/ConstructorHelpers.h"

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
	BaseLocomotion = IdleRun.Object;
	JogForward = Forward.Object;
	JogBackward = Backward.Object;
	JogLeft = Left.Object;
	JogRight = Right.Object;

	LegRootBones = { TEXT("thigh_l"), TEXT("thigh_r") };
}

void UPlayerAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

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
	if (LegRootBones != Instance->LegRootBones)
	{
		LegRootBones = Instance->LegRootBones;
		LegMaskSerial = MAX_uint16; // Rebuild the mask.
	}
	LegAnimSpeed = Instance->LegAnimSpeed;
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

	// Leg layer: the jogs are synchronized cycles, so one normalized time keeps the feet in step while blending.
	const UAnimSequence* LegA = nullptr;
	const UAnimSequence* LegB = nullptr;
	float WeightA = 1.f;
	GetLegSamples(LegA, LegB, WeightA);
	const float LegLength = FMath::Lerp(GetLength(LegB), GetLength(LegA), WeightA);
	LegPhase = WrapPhase(LegPhase + (Speed / LegAnimSpeed) / LegLength * DeltaSeconds);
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
	const float LegWeight = FMath::Clamp(Speed / LegBlendInSpeed, 0.f, 1.f);
	const UAnimSequence* LegA = nullptr;
	const UAnimSequence* LegB = nullptr;
	float WeightA = 1.f;
	GetLegSamples(LegA, LegB, WeightA);
	if (LegWeight <= 0.f || LegA == nullptr)
	{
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

	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	RefreshLegMask(Bones);
	for (const FCompactPoseBoneIndex Index : Output.Pose.ForEachBoneIndex())
	{
		if (LegMask.IsValidIndex(Index.GetInt()) && LegMask[Index.GetInt()])
		{
			Output.Pose[Index].Blend(Output.Pose[Index], Legs.Pose[Index], LegWeight);
		}
	}
	return true;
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

void FPlayerAnimInstanceProxy::GetLegSamples(const UAnimSequence*& OutA, const UAnimSequence*& OutB, float& OutWeightA) const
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

void FPlayerAnimInstanceProxy::RefreshLegMask(const FBoneContainer& Bones)
{
	if (LegMaskSerial == Bones.GetSerialNumber() && LegMask.Num() == Bones.GetCompactPoseNumBones())
	{
		return;
	}
	LegMaskSerial = Bones.GetSerialNumber();

	// Compact pose bones are sorted parents first, so a bone inherits its parent's flag.
	const FReferenceSkeleton& RefSkeleton = Bones.GetReferenceSkeleton();
	const int32 NumBones = Bones.GetCompactPoseNumBones();
	LegMask.Init(false, NumBones);
	for (int32 Index = 0; Index < NumBones; ++Index)
	{
		const FCompactPoseBoneIndex CompactIndex(Index);
		const FName BoneName = RefSkeleton.GetBoneName(Bones.MakeMeshPoseIndex(CompactIndex).GetInt());
		const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(CompactIndex);
		LegMask[Index] = LegRootBones.Contains(BoneName) || (Parent.GetInt() != INDEX_NONE && LegMask[Parent.GetInt()]);
	}
}
