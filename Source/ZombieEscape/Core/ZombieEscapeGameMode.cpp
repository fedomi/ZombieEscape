// Copyright Epic Games, Inc. All Rights Reserved.

#include "Core/ZombieEscapeGameMode.h"

#include "Core/GameFeedback.h"
#include "Enemies/ZombieBosses.h"
#include "Enemies/ZombieEscapeEnemyBase.h"
#include "Enemies/ZombieTypes.h"
#include "EngineUtils.h"
#include "Items/PassiveItemData.h"
#include "Items/Pickups.h"
#include "Kismet/GameplayStatics.h"
#include "Levels/DungeonGenerator.h"
#include "Player/PlayerStatsComponent.h"
#include "Player/ZombieEscapeCharacter.h"
#include "Player/ZombieEscapePlayerController.h"
#include "UI/ZombieEscapeHUD.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/WeaponData.h"
#include "ZombieEscape.h"

AZombieEscapeGameMode::AZombieEscapeGameMode()
{
	PlayerControllerClass = AZombieEscapePlayerController::StaticClass();
	// BP_Player (Blueprint child of the C++ character) lets camera, movement and model be tuned in the
	// editor without compiling. Falls back to the C++ class if the asset is missing.
	static ConstructorHelpers::FClassFinder<APawn> PlayerBlueprint(TEXT("/Game/Player/BP_Player"));
	DefaultPawnClass = PlayerBlueprint.Succeeded() ? PlayerBlueprint.Class.Get() : AZombieEscapeCharacter::StaticClass();
	HUDClass = AZombieEscapeHUD::StaticClass();

	// Weapon Data Assets created by Tools/Python/setup_gameplay_assets.py.
	static ConstructorHelpers::FObjectFinder<UWeaponData> Pistol(TEXT("/Game/Weapons/Data/DA_Weapon_Pistol.DA_Weapon_Pistol"));
	static ConstructorHelpers::FObjectFinder<UWeaponData> Shotgun(TEXT("/Game/Weapons/Data/DA_Weapon_Shotgun.DA_Weapon_Shotgun"));
	static ConstructorHelpers::FObjectFinder<UWeaponData> Bat(TEXT("/Game/Weapons/Data/DA_Weapon_Bat.DA_Weapon_Bat"));
	static ConstructorHelpers::FObjectFinder<UWeaponData> Flamethrower(TEXT("/Game/Weapons/Data/DA_Weapon_Flamethrower.DA_Weapon_Flamethrower"));
	static ConstructorHelpers::FObjectFinder<UWeaponData> ToxicRifle(TEXT("/Game/Weapons/Data/DA_Weapon_ToxicRifle.DA_Weapon_ToxicRifle"));
	for (UWeaponData* Weapon : { Pistol.Object, Shotgun.Object, Bat.Object, Flamethrower.Object, ToxicRifle.Object })
	{
		if (Weapon != nullptr)
		{
			WeaponPool.Add(Weapon);
		}
	}

	// Passive item Data Assets created by Tools/Python/setup_phase56_assets.py.
	static const TCHAR* ItemNames[] = {
		TEXT("RunnerBoots"), TEXT("TacticalVest"), TEXT("ExtendedMag"), TEXT("LightTrigger"), TEXT("Scope"),
		TEXT("HollowPoints"), TEXT("ExperimentalVaccine"), TEXT("ScrapMagnet"), TEXT("Adrenaline"), TEXT("LuckyPlate")
	};
	for (const TCHAR* Name : ItemNames)
	{
		const FString Path = FString::Printf(TEXT("/Game/Items/Data/DA_Item_%s.DA_Item_%s"), Name, Name);
		ConstructorHelpers::FObjectFinderOptional<UPassiveItemData> Item(*Path);
		if (Item.Get() != nullptr)
		{
			PassiveItemPool.Add(Item.Get());
		}
	}

	TestEnemyClasses = {
		AZombieBasic::StaticClass(),
		AZombieRunner::StaticClass(),
		AZombieTank::StaticClass(),
		AZombieSpitter::StaticClass(),
		AZombieExploder::StaticClass()
	};
}

void AZombieEscapeGameMode::StartPlay()
{
	Super::StartPlay();

	RunStartTime = GetWorld()->GetTimeSeconds();
	Kills = 0;
	CoinsCollected = 0;
	bRunOver = false;

	if (WeaponPool.Num() == 0 || PassiveItemPool.Num() == 0)
	{
		UE_LOG(LogZombieEscape, Warning, TEXT("Weapon or item pool empty: run Tools/Python/setup_gameplay_assets.py and setup_phase56_assets.py."));
	}

	if (UZombieEscapeGameInstance* GameInstance = GetGameInstance<UZombieEscapeGameInstance>())
	{
		if (const UGameFeedbackData* Feedback = GameInstance->GetFeedbackData())
		{
			GameInstance->PlayMusic(Feedback->GameMusic);
		}
	}

	if (bSpawnTestArenaWithoutDungeon && !TActorIterator<ADungeonGenerator>(GetWorld()))
	{
		SpawnTestArena();
	}
}

void AZombieEscapeGameMode::SpawnTestArena()
{
	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Center = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector(0.f, 0.f, 100.f);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	// One zombie of each type on an arc in front of the player.
	const int32 EnemyCount = TestEnemyClasses.Num();
	for (int32 Index = 0; Index < EnemyCount; ++Index)
	{
		const float Angle = -60.f + 120.f * (EnemyCount > 1 ? float(Index) / (EnemyCount - 1) : 0.5f);
		const FVector Location = Center + FVector(900.f, 0.f, 0.f).RotateAngleAxis(Angle, FVector::UpVector) + FVector(0.f, 0.f, 50.f);
		GetWorld()->SpawnActor<AZombieEscapeEnemyBase>(TestEnemyClasses[Index], Location, FRotator(0.f, 180.f + Angle, 0.f), SpawnParams);
	}

	// Every droppable weapon in a row behind the player.
	int32 WeaponIndex = 0;
	for (UWeaponData* Weapon : WeaponPool)
	{
		if (Weapon == nullptr || !Weapon->bCanDrop)
		{
			continue;
		}
		const FVector Location = Center + FVector(-250.f, -300.f + 150.f * WeaponIndex++, -40.f);
		const FTransform Transform(Location);
		if (AWeaponPickup* Pickup = GetWorld()->SpawnActorDeferred<AWeaponPickup>(AWeaponPickup::StaticClass(), Transform))
		{
			Pickup->SetWeaponData(Weapon);
			UGameplayStatics::FinishSpawningActor(Pickup, Transform);
		}
	}

	UE_LOG(LogZombieEscape, Log, TEXT("Test arena: %d zombies, %d weapons."), EnemyCount, WeaponIndex);
}

UWeaponData* AZombieEscapeGameMode::GetRandomLootWeapon() const
{
	TArray<UWeaponData*, TInlineAllocator<8>> Candidates;
	for (UWeaponData* Weapon : WeaponPool)
	{
		if (Weapon != nullptr && Weapon->bCanDrop)
		{
			Candidates.Add(Weapon);
		}
	}

	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const UPlayerStatsComponent* Stats = Player ? Player->FindComponentByClass<UPlayerStatsComponent>() : nullptr;
	const float RareChance = Stats ? Stats->GetStat(EPlayerStat::RareWeaponChance) : 1.f;
	return PickWeightedLootWeapon(Candidates, RareWeaponWeight * RareChance, FMath::FRand());
}

UWeaponData* AZombieEscapeGameMode::PickWeightedLootWeapon(TArrayView<UWeaponData* const> Candidates, float RareWeight, float Roll)
{
	auto WeightOf = [RareWeight](const UWeaponData* Weapon)
	{
		return Weapon->Rarity == EWeaponRarity::Rare ? FMath::Max(0.f, RareWeight) : 1.f;
	};

	float TotalWeight = 0.f;
	for (const UWeaponData* Weapon : Candidates)
	{
		TotalWeight += WeightOf(Weapon);
	}
	if (TotalWeight <= 0.f)
	{
		return Candidates.Num() > 0 ? Candidates[0] : nullptr;
	}

	float Remaining = FMath::Clamp(Roll, 0.f, 1.f) * TotalWeight;
	UWeaponData* Last = nullptr;
	for (UWeaponData* Weapon : Candidates)
	{
		const float Weight = WeightOf(Weapon);
		if (Weight <= 0.f)
		{
			continue;
		}
		Last = Weapon;
		if (Remaining < Weight)
		{
			return Weapon;
		}
		Remaining -= Weight;
	}
	return Last; // Roll == 1 or rounding.
}

UPassiveItemData* AZombieEscapeGameMode::GetRandomPassiveItem() const
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const UPlayerStatsComponent* Stats = Player ? Player->FindComponentByClass<UPlayerStatsComponent>() : nullptr;

	TArray<UPassiveItemData*, TInlineAllocator<16>> NotOwned;
	TArray<UPassiveItemData*, TInlineAllocator<16>> All;
	for (UPassiveItemData* Item : PassiveItemPool)
	{
		if (Item == nullptr)
		{
			continue;
		}
		All.Add(Item);
		if (Stats == nullptr || !Stats->HasItem(Item))
		{
			NotOwned.Add(Item);
		}
	}
	const auto& Candidates = NotOwned.Num() > 0 ? NotOwned : All;
	return Candidates.Num() > 0 ? Candidates[FMath::RandRange(0, Candidates.Num() - 1)] : nullptr;
}

void AZombieEscapeGameMode::SetActiveBoss(AZombieBoss* Boss)
{
	ActiveBoss = Boss;
}

AZombieBoss* AZombieEscapeGameMode::GetActiveBoss() const
{
	return ActiveBoss.Get();
}

void AZombieEscapeGameMode::NotifyEnemyKilled(AZombieEscapeEnemyBase* Enemy, AActor* Killer)
{
	++Kills;

	// Bosses heal through "on boss kill" items whatever finished them (fire, poison...).
	if (Cast<AZombieBoss>(Enemy) != nullptr)
	{
		const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
		if (UPlayerStatsComponent* Stats = PlayerPawn ? PlayerPawn->FindComponentByClass<UPlayerStatsComponent>() : nullptr)
		{
			Stats->NotifyBossKilled();
		}
	}

	// Kills by the player (directly or through its weapons/projectiles/effects) trigger "on kill" items.
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Player != nullptr && Killer != nullptr && (Killer == Player || Killer->GetInstigator() == Player || Killer->GetOwner() == Player))
	{
		if (UPlayerStatsComponent* Stats = Player->FindComponentByClass<UPlayerStatsComponent>())
		{
			Stats->NotifyEnemyKilled();
		}
	}
}

FRunSummary AZombieEscapeGameMode::GetRunSummary() const
{
	FRunSummary Summary;
	Summary.Kills = Kills;
	Summary.CoinsCollected = CoinsCollected;
	Summary.TimeSeconds = float((bRunOver ? RunEndTime : GetWorld()->GetTimeSeconds()) - RunStartTime);

	for (TActorIterator<ADungeonGenerator> It(GetWorld()); It; ++It)
	{
		Summary.LevelReached = It->GetCurrentLevel();
		Summary.Seed = It->GetRunSeed();
		break;
	}

	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		if (const UPlayerStatsComponent* Stats = Player->FindComponentByClass<UPlayerStatsComponent>())
		{
			Summary.ItemsCollected = Stats->GetItems().Num();
		}
	}
	return Summary;
}

void AZombieEscapeGameMode::EndRun(bool bWon)
{
	if (bRunOver)
	{
		return;
	}
	bRunOver = true;
	RunEndTime = GetWorld()->GetTimeSeconds();

	FRunSummary Summary = GetRunSummary();
	Summary.bWon = bWon;
	if (UZombieEscapeGameInstance* GameInstance = GetGameInstance<UZombieEscapeGameInstance>())
	{
		GameInstance->LastRun = Summary;
	}

	UE_LOG(LogZombieEscape, Log, TEXT("Run %s: level %d, %d kills, %d coins, %d items, %.0f s, seed %d."),
		bWon ? TEXT("won") : TEXT("lost"), Summary.LevelReached, Summary.Kills, Summary.CoinsCollected,
		Summary.ItemsCollected, Summary.TimeSeconds, Summary.Seed);
}

void AZombieEscapeGameMode::OnPlayerDied(AController* PlayerController)
{
	EndRun(false);

	if (AZombieEscapePlayerController* PC = Cast<AZombieEscapePlayerController>(PlayerController))
	{
		PC->NotifyPlayerDied();
	}
}

void AZombieEscapeGameMode::OnRunWon()
{
	EndRun(true);
	UGameFeedback::PlaySound2D(this, EFeedbackSound::LevelComplete);

	if (AZombieEscapePlayerController* PC = Cast<AZombieEscapePlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		PC->NotifyRunWon();
	}
}

void AZombieEscapeGameMode::RestartRun()
{
	// Reloading the map resets every actor: a roguelike run keeps nothing between attempts.
	// Test maps (no dungeon) reload themselves.
	FName Map = FName(*UGameplayStatics::GetCurrentLevelName(this, true));
	if (TActorIterator<ADungeonGenerator>(GetWorld()))
	{
		if (const UZombieEscapeGameInstance* GameInstance = GetGameInstance<UZombieEscapeGameInstance>())
		{
			Map = GameInstance->DungeonMapName;
		}
	}
	UGameplayStatics::SetGamePaused(this, false);
	UGameplayStatics::OpenLevel(this, Map);
}

void AZombieEscapeGameMode::ReturnToMainMenu()
{
	UGameplayStatics::SetGamePaused(this, false);
	const UZombieEscapeGameInstance* GameInstance = GetGameInstance<UZombieEscapeGameInstance>();
	UGameplayStatics::OpenLevel(this, GameInstance ? GameInstance->MainMenuMapName : FName(TEXT("/Game/Levels/L_MainMenu")));
}
