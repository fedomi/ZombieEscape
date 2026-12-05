// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "ZombieEscapeGameInstance.generated.h"

class UAudioComponent;
class UGameFeedbackData;
class USoundBase;

/** Statistics of one run, shown on the end screen. Nothing else survives a run. */
USTRUCT(BlueprintType)
struct ZOMBIEESCAPE_API FRunSummary
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Run")
	bool bWon = false;

	UPROPERTY(BlueprintReadOnly, Category = "Run")
	int32 LevelReached = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Run")
	int32 Kills = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Run")
	int32 CoinsCollected = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Run")
	int32 ItemsCollected = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Run")
	float TimeSeconds = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Run")
	int32 Seed = 0;
};

/**
 * Lives for the whole session: owns the feedback data (sounds, FX, music) and the music player.
 * It deliberately keeps no run progress (roguelike: every run starts from zero).
 */
UCLASS()
class ZOMBIEESCAPE_API UZombieEscapeGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	UZombieEscapeGameInstance();

	const UGameFeedbackData* GetFeedbackData() const { return FeedbackData; }

	/** Starts Music (looping) unless it is already playing. Null stops the music. */
	UFUNCTION(BlueprintCallable, Category = "Audio")
	void PlayMusic(USoundBase* Music);

	UPROPERTY(EditDefaultsOnly, Category = "Feedback")
	TObjectPtr<UGameFeedbackData> FeedbackData;

	/** Run summary of the last finished run, kept only so menus can show it. */
	UPROPERTY(BlueprintReadOnly, Category = "Run")
	FRunSummary LastRun;

	/** Map of a new run and of the main menu. */
	UPROPERTY(EditDefaultsOnly, Category = "Maps")
	FName DungeonMapName = TEXT("/Game/Levels/L_Dungeon");

	UPROPERTY(EditDefaultsOnly, Category = "Maps")
	FName MainMenuMapName = TEXT("/Game/Levels/L_MainMenu");

private:
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicComponent;
};
