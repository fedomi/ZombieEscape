// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ZombieEscapePlayerController.generated.h"

class UInputMappingContext;
class UInputAction;
class UUserWidget;
class AZombieEscapeHUD;

/**
 * Registers the default input mapping context and handles run-level input (restart after death).
 * Gameplay input (move, aim, fire) is bound by the possessed character.
 */
UCLASS()
class ZOMBIEESCAPE_API AZombieEscapePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AZombieEscapePlayerController();

	/** Called by the game mode when the possessed character dies. */
	void NotifyPlayerDied();

	/** Called by the game mode when the last boss is defeated. */
	void NotifyRunWon();

	UFUNCTION(BlueprintPure, Category = "Run")
	bool IsWaitingForRestart() const { return bWaitingForRestart; }

	UFUNCTION(BlueprintPure, Category = "Run")
	bool HasWonRun() const { return bRunWon; }

	/** Pauses/resumes the game and shows/hides the pause menu. */
	UFUNCTION(BlueprintCallable, Category = "Run")
	void SetGamePausedWithMenu(bool bPaused);

	// --- Debug console commands (dungeon) ---

	/** Restarts the dungeon from level 1 with the given run seed. */
	UFUNCTION(Exec)
	void DungeonSeed(int32 Seed);

	/** Regenerates the dungeon directly at level N of the current run (keeps the player's gear). */
	UFUNCTION(Exec)
	void DungeonStartLevel(int32 Level);

	/** Jumps to the next dungeon level. */
	UFUNCTION(Exec)
	void DungeonNextLevel();

	/** Teleports to the first room of a type: Start, Combat, Boss, Treasure, Shop, Secret. */
	UFUNCTION(Exec)
	void DungeonGotoRoom(const FString& RoomType);

	/** True once the death screen has been visible long enough to accept a restart. */
	UFUNCTION(BlueprintPure, Category = "Run")
	bool CanRestart() const;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> RestartAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> PauseAction;

	/** Delay before the end screen appears and accepts input, so a held button doesn't skip it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Run")
	float RestartInputDelay = 1.f;

private:
	void OnRestartPressed();
	void OnPausePressed();
	void ScheduleEndScreen();
	void ApplyMenuInputMode(UUserWidget* FocusWidget);
	AZombieEscapeHUD* GetGameHUD() const;

	bool bWaitingForRestart = false;
	bool bRunWon = false;
	double DeathTime = 0.0;
};
