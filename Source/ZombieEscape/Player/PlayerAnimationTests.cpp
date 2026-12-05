// Copyright Epic Games, Inc. All Rights Reserved.

#include "Animation/AnimSequence.h"
#include "Animation/AttributesRuntime.h"
#include "BoneContainer.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/AutomationTest.h"
#include "Player/PlayerAnimInstance.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** Rotation of Bone when Animation is sampled at Time on the player's mesh. */
	FQuat SampleBoneRotation(const UAnimSequence* Animation, const FBoneContainer& Bones, int32 MeshBoneIndex, double Time)
	{
		FCompactPose Pose;
		Pose.SetBoneContainer(&Bones);
		FBlendedCurve Curve;
		Curve.InitFrom(Bones);
		UE::Anim::FStackAttributeContainer Attributes;
		FAnimationPoseData PoseData(Pose, Curve, Attributes);
		Animation->GetAnimationPose(PoseData, FAnimExtractContext(Time));
		return Pose[Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshBoneIndex))].GetRotation();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerLegAnimationTest, "ZombieEscape.Player.LegAnimations",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FPlayerLegAnimationTest::RunTest(const FString& Parameters)
{
	const UPlayerAnimInstance* Defaults = GetDefault<UPlayerAnimInstance>();
	const UAnimSequence* Jogs[] = { Defaults->JogForward, Defaults->JogRight, Defaults->JogBackward, Defaults->JogLeft };
	for (const UAnimSequence* Jog : Jogs)
	{
		if (!TestNotNull(TEXT("Directional jog assigned"), Jog))
		{
			return false;
		}
	}
	TestNotNull(TEXT("Base locomotion assigned"), Defaults->BaseLocomotion.Get());

	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Player/Meshes/SK_Explorer_Male_01.SK_Explorer_Male_01"));
	if (!TestNotNull(TEXT("Player mesh"), Mesh))
	{
		return false;
	}

	FMemMark Mark(FMemStack::Get());
	const FReferenceSkeleton& RefSkeleton = Mesh->GetRefSkeleton();
	TArray<FBoneIndexType> Required;
	for (int32 Index = 0; Index < RefSkeleton.GetNum(); ++Index)
	{
		Required.Add(FBoneIndexType(Index));
	}
	const FBoneContainer Bones(Required, UE::Anim::FCurveFilterSettings(), *Mesh);

	const int32 Thigh = RefSkeleton.FindBoneIndex(TEXT("thigh_l"));
	if (!TestTrue(TEXT("thigh_l exists"), Thigh != INDEX_NONE))
	{
		return false;
	}
	const FQuat RefRotation = RefSkeleton.GetRefBonePose()[Thigh].GetRotation();

	// The jogs live on the Animation Starter Pack's skeleton: they must still move the player's legs
	// (bones remapped by name), and each direction must give a different leg pose.
	TArray<FQuat> Rotations;
	for (const UAnimSequence* Jog : Jogs)
	{
		const FQuat Rotation = SampleBoneRotation(Jog, Bones, Thigh, Jog->GetPlayLength() * 0.25);
		TestTrue(FString::Printf(TEXT("%s moves the thigh"), *Jog->GetName()),
			FMath::RadiansToDegrees(Rotation.AngularDistance(RefRotation)) > 5.f);
		Rotations.Add(Rotation);
	}
	for (int32 I = 0; I < Rotations.Num(); ++I)
	{
		for (int32 J = I + 1; J < Rotations.Num(); ++J)
		{
			TestTrue(FString::Printf(TEXT("%s differs from %s"), *Jogs[I]->GetName(), *Jogs[J]->GetName()),
				FMath::RadiansToDegrees(Rotations[I].AngularDistance(Rotations[J])) > 2.f);
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
