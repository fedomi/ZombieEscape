// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "UI/MinimapProjection.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMinimapProjectionTest, "ZombieEscape.UI.MinimapProjection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FMinimapProjectionTest::RunTest(const FString& Parameters)
{
	constexpr float Tolerance = 1e-4f;

	// Yaw 0, no squash: grid +X is up, +Y is right (the old top-down map).
	const FMinimapProjection Flat = FMinimapProjection::Make(0.f, 1.f);
	TestTrue(TEXT("Yaw 0: +X is up"), Flat.ProjectCell(FIntPoint(1, 0)).Equals(FVector2f(0.f, -1.f), Tolerance));
	TestTrue(TEXT("Yaw 0: +Y is right"), Flat.ProjectCell(FIntPoint(0, 1)).Equals(FVector2f(1.f, 0.f), Tolerance));

	// Yaw 45 (game camera): the +X+Y diagonal is straight up, +X goes up-left and +Y up-right.
	const float Squash = 0.64f;
	const FMinimapProjection Iso = FMinimapProjection::Make(45.f, Squash);
	const FVector2f Diagonal = Iso.ProjectCell(FIntPoint(1, 1));
	TestTrue(TEXT("Yaw 45: +X+Y points straight up"), FMath::IsNearlyZero(Diagonal.X, Tolerance) && Diagonal.Y < 0.f);
	TestTrue(TEXT("Yaw 45: vertical axis squashed by the pitch"), FMath::IsNearlyEqual(Diagonal.Y, -UE_SQRT_2 * Squash, Tolerance));
	const FVector2f PlusX = Iso.ProjectCell(FIntPoint(1, 0));
	const FVector2f PlusY = Iso.ProjectCell(FIntPoint(0, 1));
	TestTrue(TEXT("Yaw 45: +X goes up-left"), PlusX.X < 0.f && PlusX.Y < 0.f);
	TestTrue(TEXT("Yaw 45: +Y goes up-right"), PlusY.X > 0.f && PlusY.Y < 0.f);
	TestTrue(TEXT("Yaw 45: +X-Y is horizontal, to the left"),
		FMath::IsNearlyZero(Iso.ProjectCell(FIntPoint(1, -1)).Y, Tolerance) && Iso.ProjectCell(FIntPoint(1, -1)).X < 0.f);

	// The projected square of side 1 is a diamond sqrt(2) wide and sqrt(2)*squash tall.
	const FVector2f Half = Iso.ProjectedHalfExtent(1.f);
	TestTrue(TEXT("Diamond width"), FMath::IsNearlyEqual(Half.X, UE_SQRT_2 * 0.5f, Tolerance));
	TestTrue(TEXT("Diamond height"), FMath::IsNearlyEqual(Half.Y, UE_SQRT_2 * 0.5f * Squash, Tolerance));
	return true;
}

#endif
