// Copyright Epic Games, Inc. All Rights Reserved.

#include "Enemies/ZombieAnimInstance.h"

#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "AnimationRuntime.h"
#include "Enemies/ZombieEscapeEnemyBase.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Share of the recovery spent on the strike itself (snap from wind-up to lunge). */
	constexpr float StrikeShare = 0.2f;

	float WrapZombiePhase(float Phase)
	{
		return FMath::Fmod(FMath::Fmod(Phase, 1.f) + 1.f, 1.f);
	}

	/** Mesh component space: +Y is the zombie's forward, +Z up, so +X is its left. Pitching about +X raises forward. */
	const FVector PitchAxis(1.f, 0.f, 0.f);
}

bool FZombieAttackCurves::Evaluate(float Time, float Windup, float RecoverTime, float ReachPitch, float WindupPitch,
	float StrikePitch, float LeanBack, float LeanForward, float& OutArmPitch, float& OutLean)
{
	Windup = FMath::Max(Windup, 0.f);
	RecoverTime = FMath::Max(RecoverTime, KINDA_SMALL_NUMBER);
	if (Time < 0.f || Time > Windup + RecoverTime)
	{
		return false;
	}
	if (Time < Windup)
	{
		// Wind-up: arms rise over the head, body rears back.
		const float Alpha = FMath::InterpEaseOut(0.f, 1.f, Time / Windup, 2.f);
		OutArmPitch = FMath::Lerp(ReachPitch, WindupPitch, Alpha);
		OutLean = -LeanBack * Alpha;
		return true;
	}
	const float Recover = (Time - Windup) / RecoverTime;
	if (Recover < StrikeShare)
	{
		// Strike: arms slam down, body lunges forward.
		const float Alpha = Recover / StrikeShare;
		OutArmPitch = FMath::Lerp(WindupPitch, StrikePitch, Alpha);
		OutLean = FMath::Lerp(-LeanBack, LeanForward, Alpha);
		return true;
	}
	// Recovery back to the reaching pose.
	const float Alpha = FMath::InterpEaseInOut(0.f, 1.f, (Recover - StrikeShare) / (1.f - StrikeShare), 2.f);
	OutArmPitch = FMath::Lerp(StrikePitch, ReachPitch, Alpha);
	OutLean = FMath::Lerp(LeanForward, 0.f, Alpha);
	return true;
}

// ---------------------------------------------------------------------------
// Instance (game thread)
// ---------------------------------------------------------------------------

UZombieAnimInstance::UZombieAnimInstance()
{
	static ConstructorHelpers::FObjectFinder<UBlendSpace> IdleRun(TEXT("/Game/PolygonCityZombies/EpicContent/Mannequin/Animations/ThirdPerson_IdleRun_2D.ThirdPerson_IdleRun_2D"));
	BaseLocomotion = IdleRun.Object;
	ArmBones = { TEXT("upperarm_l"), TEXT("upperarm_r") };
	SpineBones = { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03") };
}

void UZombieAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	const AZombieEscapeEnemyBase* Zombie = Cast<AZombieEscapeEnemyBase>(TryGetPawnOwner());
	if (Zombie == nullptr)
	{
		Speed = 0.f;
		ArmPitch = 0.f;
		Lean = 0.f;
		return;
	}
	Speed = (Zombie->GetVelocity() * FVector(1.f, 1.f, 0.f)).Size();

	// Arms reach out once the player is close (melee range plus ReachDistance; ranged zombies too, but only near).
	bool bReach = false;
	if (Zombie->IsActive())
	{
		const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
		bReach = Player != nullptr
			&& Zombie->GetDistanceTo2D(Player) <= FMath::Min(Zombie->GetAttackRange(), 200.f) + ReachDistance;
	}
	const float TargetReach = (bReach || Zombie->IsAttacking()) ? 1.f : 0.f;
	ReachWeight = ReachBlendTime > 0.f
		? FMath::FInterpConstantTo(ReachWeight, TargetReach, DeltaSeconds, 1.f / ReachBlendTime)
		: TargetReach;

	ArmPitch = ReachPitch * ReachWeight;
	Lean = 0.f;
	float AttackArm = 0.f;
	float AttackLean = 0.f;
	if (!Zombie->IsDead() && FZombieAttackCurves::Evaluate(Zombie->GetTimeSinceAttackStart(), Zombie->GetAttackWindup(), RecoverTime,
		ReachPitch, WindupPitch, StrikePitch, LeanBack, LeanForward, AttackArm, AttackLean))
	{
		ReachWeight = 1.f;
		ArmPitch = AttackArm;
		Lean = AttackLean;
	}
}

FAnimInstanceProxy* UZombieAnimInstance::CreateAnimInstanceProxy()
{
	return new FZombieAnimInstanceProxy(this);
}

void UZombieAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete static_cast<FZombieAnimInstanceProxy*>(InProxy);
}

// ---------------------------------------------------------------------------
// Proxy (worker thread)
// ---------------------------------------------------------------------------

void FZombieAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	Super::PreUpdate(InAnimInstance, DeltaSeconds);

	const UZombieAnimInstance* Instance = CastChecked<UZombieAnimInstance>(InAnimInstance);
	BaseLocomotion = Instance->BaseLocomotion;
	if (ArmBones != Instance->ArmBones || SpineBones != Instance->SpineBones)
	{
		ArmBones = Instance->ArmBones;
		SpineBones = Instance->SpineBones;
		BoneSerial = MAX_uint16;
	}
	Speed = Instance->Speed;
	ArmPitch = Instance->ArmPitch;
	Lean = Instance->Lean;
}

void FZombieAnimInstanceProxy::Update(float DeltaSeconds)
{
	if (BaseLocomotion == nullptr)
	{
		return;
	}
	// Advance by the weighted rate of the samples around the current speed (1D, linear), like the player.
	const UAnimSequence* Below = nullptr;
	const UAnimSequence* Above = nullptr;
	float BelowX = 0.f, AboveX = 0.f;
	for (const FBlendSample& Sample : BaseLocomotion->GetBlendSamples())
	{
		const UAnimSequence* Animation = Sample.Animation;
		if (Animation == nullptr)
		{
			continue;
		}
		const float X = Sample.SampleValue.X;
		if (X <= Speed && (Below == nullptr || X > BelowX)) { Below = Animation; BelowX = X; }
		if (X >= Speed && (Above == nullptr || X < AboveX)) { Above = Animation; AboveX = X; }
	}
	const UAnimSequence* First = Below ? Below : Above;
	if (First == nullptr)
	{
		return;
	}
	float Rate = 1.f / FMath::Max(First->GetPlayLength(), KINDA_SMALL_NUMBER);
	if (Below && Above && Below != Above)
	{
		const float Alpha = FMath::GetRangePct(BelowX, AboveX, Speed);
		Rate = FMath::Lerp(1.f / FMath::Max(Below->GetPlayLength(), KINDA_SMALL_NUMBER),
			1.f / FMath::Max(Above->GetPlayLength(), KINDA_SMALL_NUMBER), Alpha);
	}
	BasePhase = WrapZombiePhase(BasePhase + Rate * DeltaSeconds);
}

void FZombieAnimInstanceProxy::SampleBase(FPoseContext& Output)
{
	if (BaseLocomotion == nullptr)
	{
		Output.ResetToRefPose();
		return;
	}
	const FBlendSample* Below = nullptr;
	const FBlendSample* Above = nullptr;
	for (const FBlendSample& Sample : BaseLocomotion->GetBlendSamples())
	{
		if (Sample.Animation == nullptr)
		{
			continue;
		}
		const float X = Sample.SampleValue.X;
		if (X <= Speed && (Below == nullptr || X > Below->SampleValue.X)) { Below = &Sample; }
		if (X >= Speed && (Above == nullptr || X < Above->SampleValue.X)) { Above = &Sample; }
	}
	auto SampleAt = [this](const UAnimSequence* Animation, FPoseContext& OutPose)
	{
		FAnimationPoseData PoseData(OutPose);
		Animation->GetAnimationPose(PoseData, FAnimExtractContext(double(BasePhase * Animation->GetPlayLength())));
	};

	const FBlendSample* First = Below ? Below : Above;
	if (First == nullptr)
	{
		Output.ResetToRefPose();
		return;
	}
	if (Below && Above && Below != Above)
	{
		FPoseContext PoseA(this);
		FPoseContext PoseB(this);
		SampleAt(Below->Animation, PoseA);
		SampleAt(Above->Animation, PoseB);
		const float Alpha = FMath::GetRangePct(Below->SampleValue.X, Above->SampleValue.X, Speed);
		FAnimationPoseData DataA(PoseA), DataB(PoseB), OutData(Output);
		FAnimationRuntime::BlendTwoPosesTogether(DataA, DataB, 1.f - Alpha, OutData);
	}
	else
	{
		SampleAt(First->Animation, Output);
	}
}

void FZombieAnimInstanceProxy::RefreshBones(const FBoneContainer& Bones)
{
	if (BoneSerial == Bones.GetSerialNumber())
	{
		return;
	}
	BoneSerial = Bones.GetSerialNumber();
	auto Find = [&Bones](const TArray<FName>& Names, TArray<FCompactPoseBoneIndex>& Out)
	{
		Out.Reset();
		for (const FName& Name : Names)
		{
			const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(Name);
			if (MeshIndex != INDEX_NONE)
			{
				const FCompactPoseBoneIndex Compact = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
				if (Compact.GetInt() != INDEX_NONE)
				{
					Out.Add(Compact);
				}
			}
		}
	};
	Find(ArmBones, ArmIndices);
	Find(SpineBones, SpineIndices);
}

bool FZombieAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	SampleBase(Output);
	if (FMath::IsNearlyZero(ArmPitch) && FMath::IsNearlyZero(Lean))
	{
		return true;
	}

	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	RefreshBones(Bones);

	// Parent rotations of the unmodified pose: each delta is a rotation about the mesh's left axis expressed in
	// component space, turned into the bone's local space (Parent^-1 * Delta * Parent * Local).
	FCSPose<FCompactPose> PoseCS;
	PoseCS.InitPose(Output.Pose);
	auto RotateInComponentSpace = [&](const FCompactPoseBoneIndex Index, float Degrees)
	{
		const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Index);
		const FQuat ParentRotation = Parent.GetInt() != INDEX_NONE ? PoseCS.GetComponentSpaceTransform(Parent).GetRotation() : FQuat::Identity;
		const FQuat Delta(PitchAxis, FMath::DegreesToRadians(Degrees));
		FTransform& Bone = Output.Pose[Index];
		Bone.SetRotation((ParentRotation.Inverse() * Delta * ParentRotation * Bone.GetRotation()).GetNormalized());
	};

	// Arms pitch forward/up (+). The body leans forward (+): rotating about +X pitches up, so lean uses -angle.
	for (const FCompactPoseBoneIndex Index : ArmIndices)
	{
		RotateInComponentSpace(Index, ArmPitch);
	}
	if (SpineIndices.Num() > 0)
	{
		for (const FCompactPoseBoneIndex Index : SpineIndices)
		{
			RotateInComponentSpace(Index, -Lean / SpineIndices.Num());
		}
	}
	return true;
}
