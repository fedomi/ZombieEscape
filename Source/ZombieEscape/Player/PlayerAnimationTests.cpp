// Copyright Epic Games, Inc. All Rights Reserved.

#include "Animation/AnimSequence.h"
#include "Animation/AttributesRuntime.h"
#include "BoneContainer.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/AutomationTest.h"
#include "Player/PlayerAnimInstance.h"
#include "Weapons/WeaponData.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerArmRaiseTest, "ZombieEscape.Player.ArmRaise",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FPlayerArmRaiseTest::RunTest(const FString& Parameters)
{
	const UPlayerAnimInstance* Defaults = GetDefault<UPlayerAnimInstance>();
	if (!TestNotNull(TEXT("Arm raised pose assigned"), Defaults->ArmRaisedPose.Get()))
	{
		return false;
	}

	// Only the pistol raises the arm.
	const UWeaponData* Pistol = LoadObject<UWeaponData>(nullptr, TEXT("/Game/Weapons/Data/DA_Weapon_Pistol.DA_Weapon_Pistol"));
	const UWeaponData* Shotgun = LoadObject<UWeaponData>(nullptr, TEXT("/Game/Weapons/Data/DA_Weapon_Shotgun.DA_Weapon_Shotgun"));
	if (TestNotNull(TEXT("Pistol data"), Pistol))
	{
		TestTrue(TEXT("Pistol raises the arm"), Pistol->bRaiseArmWhenFiring);
	}
	if (TestNotNull(TEXT("Shotgun data"), Shotgun))
	{
		TestFalse(TEXT("Shotgun does not raise the arm"), Shotgun->bRaiseArmWhenFiring);
	}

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

	// The aim pose must lift the upper arm well away from the reference pose on the player's skeleton.
	const int32 UpperArm = RefSkeleton.FindBoneIndex(TEXT("upperarm_r"));
	TestTrue(TEXT("Arm root bone exists"), RefSkeleton.FindBoneIndex(Defaults->ArmRootBone) != INDEX_NONE);
	if (!TestTrue(TEXT("upperarm_r exists"), UpperArm != INDEX_NONE))
	{
		return false;
	}
	const FQuat Raised = SampleBoneRotation(Defaults->ArmRaisedPose, Bones, UpperArm, 0.0);
	const FQuat Reference = RefSkeleton.GetRefBonePose()[UpperArm].GetRotation();
	TestTrue(TEXT("Aim pose lifts the arm"), FMath::RadiansToDegrees(Raised.AngularDistance(Reference)) > 20.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerMeleeSwingTest, "ZombieEscape.Player.MeleeSwing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FPlayerMeleeSwingTest::RunTest(const FString& Parameters)
{
	// Wind-up 0.06 s, swing 0.14 s, return 0.25 s; arm 75 deg forward, 55 right, 70 left; spine 25.
	float Pitch = 0.f, Yaw = 0.f, Spine = 0.f;
	auto Eval = [&](float Time)
	{
		return FMeleeSwingCurves::Evaluate(Time, 0.06f, 0.14f, 0.25f, 75.f, 55.f, 70.f, 25.f, Pitch, Yaw, Spine);
	};
	TestFalse(TEXT("No swing"), Eval(-1.f));
	TestFalse(TEXT("Swing over"), Eval(0.5f));
	TestTrue(TEXT("Start"), Eval(0.f));
	TestEqual(TEXT("Starts at rest"), Yaw, 0.f);
	TestTrue(TEXT("End of wind-up"), Eval(0.06f));
	TestEqual(TEXT("Bat pulled to the right"), Yaw, 55.f, 0.01f);
	TestEqual(TEXT("Arm forward"), Pitch, 75.f, 0.01f);
	TestTrue(TEXT("End of swing"), Eval(0.2f));
	TestEqual(TEXT("Bat across to the left"), Yaw, -70.f, 0.01f);
	TestEqual(TEXT("Torso twisted left"), Spine, -25.f, 0.01f);
	TestTrue(TEXT("End of return"), Eval(0.45f));
	TestEqual(TEXT("Back at rest"), Yaw, 0.f, 0.01f);
	TestEqual(TEXT("Arm lowered"), Pitch, 0.f, 0.01f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
