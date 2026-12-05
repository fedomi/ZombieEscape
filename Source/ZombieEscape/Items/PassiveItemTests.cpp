// Copyright Epic Games, Inc. All Rights Reserved.

#include "Core/ZombieEscapeGameMode.h"
#include "Misc/AutomationTest.h"
#include "Player/PlayerStatsComponent.h"
#include "Weapons/WeaponData.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerStatFormulaTest, "ZombieEscape.Items.StatFormula",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FPlayerStatFormulaTest::RunTest(const FString& Parameters)
{
	using S = UPlayerStatsComponent;

	// Defaults: the new item stats are off without items, multipliers are neutral.
	TestEqual(TEXT("MaxAmmo default"), S::GetDefaultStatValue(EPlayerStat::MaxAmmo), 1.f);
	TestEqual(TEXT("RareWeaponChance default"), S::GetDefaultStatValue(EPlayerStat::RareWeaponChance), 1.f);
	TestEqual(TEXT("PoisonImmunity default"), S::GetDefaultStatValue(EPlayerStat::PoisonImmunity), 0.f);
	TestEqual(TEXT("MagnetRadius default"), S::GetDefaultStatValue(EPlayerStat::MagnetRadius), 0.f);
	TestEqual(TEXT("LifeOnBossKill default"), S::GetDefaultStatValue(EPlayerStat::LifeOnBossKill), 0.f);

	// (Base + Flat) * (1 + Percent).
	TestEqual(TEXT("Extended mag +50%"), S::ComputeStat(EPlayerStat::MaxAmmo, 1.f, 0.f, 0.5f), 1.5f);
	TestEqual(TEXT("Lucky plate +100%"), S::ComputeStat(EPlayerStat::RareWeaponChance, 1.f, 0.f, 1.f), 2.f);
	TestEqual(TEXT("Tactical vest +25"), S::ComputeStat(EPlayerStat::MaxHealth, 100.f, 25.f, 0.f), 125.f);
	TestEqual(TEXT("Magnet radius"), S::ComputeStat(EPlayerStat::MagnetRadius, 0.f, 600.f, 0.f), 600.f);
	TestEqual(TEXT("Vaccine"), S::ComputeStat(EPlayerStat::PoisonImmunity, 0.f, 1.f, 0.f), 1.f);

	// Clamps: flat stats never go negative, multipliers keep a floor.
	TestEqual(TEXT("Magnet radius floor"), S::ComputeStat(EPlayerStat::MagnetRadius, 0.f, -100.f, 0.f), 0.f);
	TestEqual(TEXT("Multiplier floor"), S::ComputeStat(EPlayerStat::MoveSpeed, 1.f, 0.f, -5.f), 0.1f);
	TestEqual(TEXT("Damage reduction cap"), S::ComputeStat(EPlayerStat::DamageReduction, 0.f, 2.f, 0.f), 0.8f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeaponRarityLootTest, "ZombieEscape.Items.WeaponRarityLoot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FWeaponRarityLootTest::RunTest(const FString& Parameters)
{
	UWeaponData* Common = NewObject<UWeaponData>();
	UWeaponData* Rare = NewObject<UWeaponData>();
	Rare->Rarity = EWeaponRarity::Rare;
	TArray<UWeaponData*> Candidates = { Common, Rare };

	auto RareShare = [&Candidates](float RareWeight)
	{
		constexpr int32 Steps = 1000;
		int32 RareCount = 0;
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			const float Roll = (Step + 0.5f) / Steps;
			RareCount += AZombieEscapeGameMode::PickWeightedLootWeapon(Candidates, RareWeight, Roll)->Rarity == EWeaponRarity::Rare;
		}
		return float(RareCount) / Steps;
	};

	// Common weighs 1: rare share = w / (1 + w).
	TestTrue(TEXT("Rare at half weight is 1/3"), FMath::IsNearlyEqual(RareShare(0.5f), 1.f / 3.f, 0.01f));
	TestTrue(TEXT("Lucky plate doubles rare weight: 1/2"), FMath::IsNearlyEqual(RareShare(1.f), 0.5f, 0.01f));
	TestEqual(TEXT("Zero weight never picks rare"), RareShare(0.f), 0.f);

	TestTrue(TEXT("Roll 1 still returns a weapon"), AZombieEscapeGameMode::PickWeightedLootWeapon(Candidates, 0.5f, 1.f) != nullptr);
	TestTrue(TEXT("No candidates"), AZombieEscapeGameMode::PickWeightedLootWeapon(TArray<UWeaponData*>(), 0.5f, 0.3f) == nullptr);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
