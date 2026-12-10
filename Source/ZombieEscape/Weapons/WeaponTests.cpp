// Copyright Epic Games, Inc. All Rights Reserved.

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Weapons/WeaponBase.h"
#include "Weapons/WeaponData.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeaponKnockbackFalloffTest, "ZombieEscape.Weapons.KnockbackFalloff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FWeaponKnockbackFalloffTest::RunTest(const FString& Parameters)
{
	UWeaponData* Data = NewObject<UWeaponData>();
	Data->PointBlankKnockbackMultiplier = 2.5f;
	Data->MaxRangeKnockbackMultiplier = 0.3f;

	Data->bKnockbackScalesWithDistance = false;
	TestEqual(TEXT("Off: always 1"), Data->GetKnockbackMultiplier(0.f, 750.f), 1.f);

	Data->bKnockbackScalesWithDistance = true;
	TestEqual(TEXT("Point blank"), Data->GetKnockbackMultiplier(0.f, 750.f), 2.5f);
	TestEqual(TEXT("Max range"), Data->GetKnockbackMultiplier(750.f, 750.f), 0.3f);
	TestEqual(TEXT("Half range"), Data->GetKnockbackMultiplier(375.f, 750.f), 1.4f, 0.001f);
	TestEqual(TEXT("Beyond range clamps"), Data->GetKnockbackMultiplier(2000.f, 750.f), 0.3f);
	TestTrue(TEXT("Closer pushes harder"), Data->GetKnockbackMultiplier(100.f, 750.f) > Data->GetKnockbackMultiplier(500.f, 750.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeaponMagazineTest, "ZombieEscape.Weapons.Magazine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FWeaponMagazineTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();

	UWeaponData* Data = NewObject<UWeaponData>();
	Data->FireMode = EWeaponFireMode::Trace;
	Data->MaxAmmo = 5;
	Data->MagazineSize = 3;
	Data->ReloadTime = 0.f; // Instant: no timer needed in the test.

	AActor* Wielder = World->SpawnActor<AActor>();
	FActorSpawnParameters Params;
	Params.Owner = Wielder;
	AWeaponBase* Weapon = World->SpawnActor<AWeaponBase>(AWeaponBase::StaticClass(), FTransform::Identity, Params);

	Weapon->InitializeWeapon(Data);
	TestTrue(TEXT("Firearm uses a magazine"), Weapon->UsesMagazine());
	TestEqual(TEXT("Full magazine"), Weapon->GetMagazineAmmo(), 3);
	TestEqual(TEXT("Full reserve"), Weapon->GetAmmo(), 5);
	TestFalse(TEXT("No reload with a full magazine"), Weapon->StartReload());

	Weapon->InitializeWeapon(Data, 4);
	TestEqual(TEXT("Given ammo loads the magazine first"), Weapon->GetMagazineAmmo(), 3);
	TestEqual(TEXT("Rest goes to the reserve"), Weapon->GetAmmo(), 1);

	TestTrue(TEXT("Shot fired"), Weapon->TryFire(FVector::ForwardVector));
	TestEqual(TEXT("Shot taken from the magazine"), Weapon->GetMagazineAmmo(), 2);
	TestEqual(TEXT("Reserve untouched by shooting"), Weapon->GetAmmo(), 1);

	TestTrue(TEXT("Reload starts"), Weapon->StartReload());
	TestEqual(TEXT("Reload fills from the reserve"), Weapon->GetMagazineAmmo(), 3);
	TestEqual(TEXT("Reserve spent"), Weapon->GetAmmo(), 0);
	TestFalse(TEXT("Not reloading after an instant reload"), Weapon->IsReloading());

	Weapon->InitializeWeapon(Data, 2);
	TestEqual(TEXT("Partial magazine"), Weapon->GetMagazineAmmo(), 2);
	TestFalse(TEXT("No reload with an empty reserve"), Weapon->StartReload());
	TestTrue(TEXT("Still has ammo"), Weapon->HasAmmo());

	Data->bInfiniteAmmo = true;
	Weapon->InitializeWeapon(Data, 1);
	TestTrue(TEXT("Infinite reserve reloads"), Weapon->StartReload());
	TestEqual(TEXT("Infinite reserve fills the magazine"), Weapon->GetMagazineAmmo(), 3);

	Data->FireMode = EWeaponFireMode::Melee;
	Weapon->InitializeWeapon(Data);
	TestFalse(TEXT("Melee has no magazine"), Weapon->UsesMagazine());
	TestFalse(TEXT("Melee never reloads"), Weapon->StartReload());

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
