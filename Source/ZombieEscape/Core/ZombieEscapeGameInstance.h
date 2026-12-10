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

	/** Main menu picture of this game session: picked at random the first time (one per launch), then kept. -1 if Count is 0. */
	int32 GetMenuBackgroundIndex(int32 Count);

	/** Re-applies the music volume (feedback data times the player's option) to the playing track. */
	void RefreshMusicVolume();

	UPROPERTY(EditDefaultsOnly, Category = "Feedback")
	TObjectPtr<UGameFeedbackData> FeedbackData;

	/** Player look picked on the character selection screen (index into the character's PlayerModels; -1 = default). */
	UPROPERTY(BlueprintReadWrite, Category = "Run")
	int32 SelectedPlayerModel = INDEX_NONE;

	/** Run summary of the last finished run, kept only so menus can show it. */
	UPROPERTY(BlueprintReadOnly, Category = "Run")
	FRunSummary LastRun;

	/** Map of a new run and of the main menu. */
	UPROPERTY(EditDefaultsOnly, Category = "Maps")
	FName DungeonMapName = TEXT("/Game/Levels/L_Dungeon");

	UPROPERTY(EditDefaultsOnly, Category = "Maps")
	FName MainMenuMapName = TEXT("/Game/Levels/L_MainMenu");

protected:
	/** Applies the saved audio options once the audio device exists. */
	virtual void OnStart() override;

private:
	float GetMusicVolume() const;

	/** Music or master volume at 0: the track is stopped rather than played silently. */
	bool IsMusicMuted() const;

	int32 MenuBackgroundIndex = INDEX_NONE;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicComponent;

	/** Track the current map asked for (kept while the music is muted, to start it again). */
	UPROPERTY(Transient)
	TObjectPtr<USoundBase> CurrentMusic;
};
