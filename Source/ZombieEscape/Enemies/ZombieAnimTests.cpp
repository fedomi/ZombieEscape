// Copyright Epic Games, Inc. All Rights Reserved.

#include "Enemies/ZombieAnimInstance.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FZombieAttackCurvesTest, "ZombieEscape.Enemies.AttackAnimation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FZombieAttackCurvesTest::RunTest(const FString& Parameters)
{
	// Windup 0.35 s, recovery 0.4 s; reach 70, wind-up 125, strike 20; lean back 10, forward 24.
	auto Eval = [](float Time, float& Arm, float& Lean)
	{
		return FZombieAttackCurves::Evaluate(Time, 0.35f, 0.4f, 70.f, 125.f, 20.f, 10.f, 24.f, Arm, Lean);
	};
	float Arm = 0.f, Lean = 0.f;

	TestFalse(TEXT("No attack yet"), Eval(-1.f, Arm, Lean));
	TestFalse(TEXT("Attack over"), Eval(0.8f, Arm, Lean));

	TestTrue(TEXT("Start"), Eval(0.f, Arm, Lean));
	TestEqual(TEXT("Starts from the reach pose"), Arm, 70.f);
	TestEqual(TEXT("Starts upright"), Lean, 0.f);

	TestTrue(TEXT("Wind-up"), Eval(0.3f, Arm, Lean));
	TestTrue(TEXT("Arms raised while winding up"), Arm > 110.f);
	TestTrue(TEXT("Leaning back while winding up"), Lean < -8.f);

	TestTrue(TEXT("Strike"), Eval(0.35f + 0.08f, Arm, Lean));
	TestEqual(TEXT("Arms slammed down"), Arm, 20.f, 0.01f);
	TestEqual(TEXT("Full lunge"), Lean, 24.f, 0.01f);

	TestTrue(TEXT("End of recovery"), Eval(0.75f, Arm, Lean));
	TestEqual(TEXT("Back to reach"), Arm, 70.f, 0.01f);
	TestEqual(TEXT("Back upright"), Lean, 0.f, 0.01f);
	return true;
}

#endif
