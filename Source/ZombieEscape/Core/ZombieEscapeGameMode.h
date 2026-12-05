// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Core/ZombieEscapeGameInstance.h"
#include "GameFramework/GameModeBase.h"
#include "ZombieEscapeGameMode.generated.h"

class AZombieBoss;
class AZombieEscapeEnemyBase;
class UPassiveItemData;
class UWeaponData;

/**
 * Run manager: starts the run (music, timer), tracks its statistics, and ends it on death or victory.
 * Restarting always reloads the dungeon map, so a new run keeps nothing from the previous one.
 */
UCLASS(minimalapi)
class AZombieEscapeGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AZombieEscapeGameMode();

	/** Called by the player character when its health reaches zero. */
	void OnPlayerDied(AController* PlayerController);

	/** Called by the dungeon generator after the last level's boss. */
	void OnRunWon();

	/** Starts a brand-new run by reloading the dungeon (no progress is kept). */
	UFUNCTION(BlueprintCallable, Category = "Run")
	void RestartRun();

	UFUNCTION(BlueprintCallable, Category = "Run")
	void ReturnToMainMenu();

	UFUNCTION(BlueprintPure, Category = "Run")
	bool IsRunOver() const { return bRunOver; }

	/** Statistics of the run so far (or final, once over). */
	UFUNCTION(BlueprintPure, Category = "Run")
	FRunSummary GetRunSummary() const;

	void NotifyEnemyKilled(AZombieEscapeEnemyBase* Enemy, AActor* Killer);
	void NotifyCoinsCollected(int32 Amount) { CoinsCollected += Amount; }

	void SetActiveBoss(AZombieBoss* Boss);

	UFUNCTION(BlueprintPure, Category = "Run")
	AZombieBoss* GetActiveBoss() const;

	/** Random weapon that can appear as loot (zombie drops, shops). */
	UFUNCTION(BlueprintPure, Category = "Loot")
	UWeaponData* GetRandomLootWeapon() const;

	/** Random passive item the player doesn't own yet (falls back to any item when all are owned). */
	UFUNCTION(BlueprintPure, Category = "Loot")
	UPassiveItemData* GetRandomPassiveItem() const;

	const TArray<TObjectPtr<UWeaponData>>& GetWeaponPool() const { return WeaponPool; }

	/**
	 * Weighted pick among Candidates: common weapons weigh 1, rare weapons RareWeight.
	 * Roll is in [0, 1). Returns null when there is no candidate.
	 */
	static UWeaponData* PickWeightedLootWeapon(TArrayView<UWeaponData* const> Candidates, float RareWeight, float Roll);

protected:
	virtual void StartPlay() override;

	/** Every weapon of the game. Those with bCanDrop can appear as loot. */
	UPROPERTY(EditDefaultsOnly, Category = "Loot")
	TArray<TObjectPtr<UWeaponData>> WeaponPool;

	/** Loot weight of a rare weapon relative to a common one (1), before the lucky plate item. */
	UPROPERTY(EditDefaultsOnly, Category = "Loot", meta = (ClampMin = "0"))
	float RareWeaponWeight = 0.5f;

	/** The ten passive items. */
	UPROPERTY(EditDefaultsOnly, Category = "Loot")
	TArray<TObjectPtr<UPassiveItemData>> PassiveItemPool;

	/** In maps without a DungeonGenerator (test maps), spawn one zombie of each type and every weapon. */
	UPROPERTY(EditDefaultsOnly, Category = "Testing")
	bool bSpawnTestArenaWithoutDungeon = true;

	UPROPERTY(EditDefaultsOnly, Category = "Testing")
	TArray<TSubclassOf<AZombieEscapeEnemyBase>> TestEnemyClasses;

private:
	void SpawnTestArena();
	void EndRun(bool bWon);

	TWeakObjectPtr<AZombieBoss> ActiveBoss;
	double RunStartTime = 0.0;
	double RunEndTime = 0.0;
	int32 Kills = 0;
	int32 CoinsCollected = 0;
	bool bRunOver = false;
};
